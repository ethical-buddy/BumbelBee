#include "cluster.h"

#include "console.h"
#include "memory.h"
#include "pit.h"
#include "serial.h"
#include "string.h"
#include "trace.h"
#include "virtio_net.h"

#define CLUSTER_MAX_PEERS 8
#define CLUSTER_MAX_OBJECTS 8
#define CLUSTER_ETHER_TYPE 0x88b5
#define CLUSTER_MAGIC 0x42424e45u
#define CLUSTER_VERSION 1
#define CLUSTER_HEARTBEAT_TICKS 50
/* Dono windows start hote time pause ho sakte hain, timeout thoda bada rakho. */
#define CLUSTER_PEER_TIMEOUT 1200
#define CLUSTER_JOB_TIMEOUT 500
#define CLUSTER_MSG_HELLO 1
#define CLUSTER_MSG_PRIME_TASK 2
#define CLUSTER_MSG_PRIME_RESULT 3
#define CLUSTER_MSG_STORE 4
#define CLUSTER_MSG_STORE_ACK 5
#define CLUSTER_MSG_GET 6
#define CLUSTER_MSG_VALUE 7

struct cluster_message {
    u32 magic;
    u16 version;
    u16 type;
    u32 src_id;
    u32 seq;
    u32 start;
    u32 end;
    u32 result;
    u32 ram_kb;
    u16 cpu_count;
    u8 key_len;
    u8 value_len;
    char key[16];
    char value[48];
    u32 checksum;
} __attribute__((packed));

struct cluster_peer {
    int used;
    int online;
    u32 id;
    u32 ram_kb;
    u16 cpu_count;
    u8 mac[6];
    u64 last_seen;
};

struct cluster_object {
    int used;
    char key[16];
    char value[48];
};

static int link_ready;
static u32 local_id = 1;
static u32 sequence;
static u64 last_heartbeat;
static u32 heartbeat_tx_ok;
static u32 heartbeat_tx_fail;
static u32 heartbeat_rx;
static u8 local_mac[6];
static struct cluster_peer peers[CLUSTER_MAX_PEERS];
static struct cluster_object objects[CLUSTER_MAX_OBJECTS];
static u32 active_job;
static u32 job_pending;
static u32 job_total;
static u32 job_sum;
static int job_active;
static u32 kv_wait_seq;
static u32 kv_wait_pending;
static int kv_wait_active;

static void cluster_println(const char *s) {
    console_printf("%s\n", s);
    serial_printf("%s\n", s);
}

static u32 message_checksum(const struct cluster_message *message) {
    const u8 *bytes = (const u8 *)message;
    u32 hash = 2166136261u;
    for (u32 i = 0; i < sizeof(*message) - sizeof(message->checksum); ++i) {
        hash = (hash ^ bytes[i]) * 16777619u;
    }
    return hash;
}

static struct cluster_peer *find_peer(u32 id) {
    for (u32 i = 0; i < CLUSTER_MAX_PEERS; ++i) {
        if (peers[i].used && peers[i].id == id) {
            return &peers[i];
        }
    }
    return NULL;
}

static struct cluster_peer *learn_peer(u32 id, const u8 mac[6]) {
    struct cluster_peer *peer = find_peer(id);
    if (id == local_id) {
        return NULL;
    }
    if (!peer) {
        for (u32 i = 0; i < CLUSTER_MAX_PEERS; ++i) {
            if (!peers[i].used) {
                peer = &peers[i];
                memset(peer, 0, sizeof(*peer));
                peer->used = 1;
                peer->id = id;
                break;
            }
        }
    }
    if (!peer) {
        return NULL;
    }
    if (!peer->online) {
        console_printf("[mesh] peer %u discovered\n", id);
        serial_printf("[mesh] peer %u discovered\n", id);
    }
    peer->online = 1;
    peer->last_seen = pit_ticks();
    memcpy(peer->mac, mac, sizeof(peer->mac));
    return peer;
}

static int send_message(const u8 destination[6], const struct cluster_message *source) {
    u8 frame[14 + sizeof(struct cluster_message)];
    struct cluster_message message = *source;
    u64 previous_cause = trace_cause_current();
    memcpy(frame, destination, 6);
    memcpy(frame + 6, local_mac, 6);
    frame[12] = (u8)(CLUSTER_ETHER_TYPE >> 8);
    frame[13] = (u8)CLUSTER_ETHER_TYPE;
    message.magic = CLUSTER_MAGIC;
    message.version = CLUSTER_VERSION;
    message.src_id = local_id;
    message.ram_kb = (u32)(memory_free_bytes() / 1024);
    message.cpu_count = 1;
    message.checksum = message_checksum(&message);
    memcpy(frame + 14, &message, sizeof(message));
    if (trace_is_recording() && message.type != CLUSTER_MSG_HELLO) {
        u64 event_id = trace_record(TRACE_EVENT_NET, 0, 0xc1000000u | message.type, message.seq);
        trace_cause_push(event_id);
    }
    {
        int result = virtio_net_send(frame, sizeof(frame));
        trace_cause_pop(previous_cause);
        return result;
    }
}

static int send_broadcast(struct cluster_message *message) {
    static const u8 broadcast_mac[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    return send_message(broadcast_mac, message);
}

static int send_to_peer(struct cluster_peer *peer, struct cluster_message *message) {
    if (!peer || !peer->online) {
        return -1;
    }
    return send_message(peer->mac, message);
}

static struct cluster_object *find_object(const char *key) {
    for (u32 i = 0; i < CLUSTER_MAX_OBJECTS; ++i) {
        if (objects[i].used && strcmp(objects[i].key, key) == 0) {
            return &objects[i];
        }
    }
    return NULL;
}

static int store_object(const char *key, const char *value) {
    struct cluster_object *object = find_object(key);
    if (!object) {
        for (u32 i = 0; i < CLUSTER_MAX_OBJECTS; ++i) {
            if (!objects[i].used) {
                object = &objects[i];
                object->used = 1;
                break;
            }
        }
    }
    if (!object) {
        return -1;
    }
    memset(object->key, 0, sizeof(object->key));
    memset(object->value, 0, sizeof(object->value));
    memcpy(object->key, key, strlen(key));
    memcpy(object->value, value, strlen(value));
    return 0;
}

static int is_prime(u32 value) {
    if (value < 2) return 0;
    if ((value & 1u) == 0) return value == 2;
    for (u32 divisor = 3; divisor <= value / divisor; divisor += 2) {
        if (value % divisor == 0) return 0;
    }
    return 1;
}

static u32 count_primes(u32 start, u32 end) {
    u32 count = (start <= 2 && end > 2) ? 1 : 0;
    u32 candidate = start < 3 ? 3 : start;
    if ((candidate & 1u) == 0) candidate++;
    for (; candidate < end; candidate += 2) {
        count += (u32)is_prime(candidate);
    }
    return count;
}

static void send_prime_result(u32 destination_id, u32 job_id, u32 result) {
    struct cluster_peer *peer = find_peer(destination_id);
    struct cluster_message response;
    memset(&response, 0, sizeof(response));
    response.type = CLUSTER_MSG_PRIME_RESULT;
    response.seq = job_id;
    response.result = result;
    send_to_peer(peer, &response);
}

static void handle_message(const u8 *source_mac, const struct cluster_message *message) {
    struct cluster_peer *peer;
    if (message->magic != CLUSTER_MAGIC || message->version != CLUSTER_VERSION ||
        message->checksum != message_checksum(message)) {
        return;
    }
    if (message->type == CLUSTER_MSG_HELLO) {
        heartbeat_rx++;
    }
    peer = learn_peer(message->src_id, source_mac);
    if (peer) {
        peer->ram_kb = message->ram_kb;
        peer->cpu_count = message->cpu_count;
    }
    if (message->type == CLUSTER_MSG_HELLO) {
        return;
    }
    if (message->type == CLUSTER_MSG_PRIME_TASK) {
        u32 result;
        console_printf("[mesh] node %u computing job %u range [%u,%u)\n",
                       local_id, message->seq, message->start, message->end);
        serial_printf("[mesh] node %u computing job %u range [%u,%u)\n",
                      local_id, message->seq, message->start, message->end);
        result = count_primes(message->start, message->end);
        console_printf("[mesh] node %u result=%u for job %u\n", local_id, result, message->seq);
        serial_printf("[mesh] node %u result=%u for job %u\n", local_id, result, message->seq);
        send_prime_result(message->src_id, message->seq, result);
        return;
    }
    if (message->type == CLUSTER_MSG_PRIME_RESULT) {
        if (job_active && message->seq == active_job && job_pending) {
            job_sum += message->result;
            job_total = job_sum;
            job_pending--;
            console_printf("[mesh] result received from node %u pending=%u\n", message->src_id, job_pending);
            serial_printf("[mesh] result received from node %u pending=%u\n", message->src_id, job_pending);
        }
        return;
    }
    if (message->type == CLUSTER_MSG_STORE) {
        if (message->key_len && message->key_len < sizeof(message->key) &&
            message->value_len < sizeof(message->value)) {
            char key[16];
            char value[48];
            struct cluster_message ack;
            memset(key, 0, sizeof(key));
            memset(value, 0, sizeof(value));
            memcpy(key, message->key, message->key_len);
            memcpy(value, message->value, message->value_len);
            if (store_object(key, value) == 0) {
                memset(&ack, 0, sizeof(ack));
                ack.type = CLUSTER_MSG_STORE_ACK;
                ack.seq = message->seq;
                send_to_peer(peer, &ack);
                console_printf("[mesh] object '%s' replicated into node %u RAM\n", key, local_id);
                serial_printf("[mesh] object '%s' replicated into node %u RAM\n", key, local_id);
            }
        }
        return;
    }
    if (message->type == CLUSTER_MSG_STORE_ACK) {
        if (kv_wait_active && message->seq == kv_wait_seq && kv_wait_pending) {
            kv_wait_pending--;
        }
        return;
    }
    if (message->type == CLUSTER_MSG_GET) {
        struct cluster_object *object = NULL;
        struct cluster_message response;
        char key[16];
        memset(key, 0, sizeof(key));
        if (message->key_len && message->key_len < sizeof(message->key)) {
            memcpy(key, message->key, message->key_len);
            object = find_object(key);
        }
        if (object) {
            memset(&response, 0, sizeof(response));
            response.type = CLUSTER_MSG_VALUE;
            response.seq = message->seq;
            response.key_len = (u8)strlen(object->key);
            response.value_len = (u8)strlen(object->value);
            memcpy(response.key, object->key, response.key_len);
            memcpy(response.value, object->value, response.value_len);
            send_to_peer(peer, &response);
        }
        return;
    }
    if (message->type == CLUSTER_MSG_VALUE) {
        if (kv_wait_active && message->seq == kv_wait_seq &&
            message->key_len && message->key_len < sizeof(message->key) &&
            message->value_len < sizeof(message->value)) {
            char key[16];
            char value[48];
            memset(key, 0, sizeof(key));
            memset(value, 0, sizeof(value));
            memcpy(key, message->key, message->key_len);
            memcpy(value, message->value, message->value_len);
            if (store_object(key, value) == 0) {
                kv_wait_pending = 0;
            }
        }
    }
}

static void poll_frames(void) {
    u8 frame[1514];
    for (u32 budget = 0; budget < 16; ++budget) {
        int length = virtio_net_receive(frame, sizeof(frame));
        struct cluster_message message;
        if (length <= 0) {
            break;
        }
        if (length < 14 + (int)sizeof(message) ||
            frame[12] != (u8)(CLUSTER_ETHER_TYPE >> 8) || frame[13] != (u8)CLUSTER_ETHER_TYPE) {
            continue;
        }
        memcpy(&message, frame + 14, sizeof(message));
        if (trace_is_recording() && message.type != CLUSTER_MSG_HELLO) {
            u64 event_id = trace_record(TRACE_EVENT_NET, 0, 0xc2000000u | message.type, message.seq);
            u64 previous_cause = trace_cause_push(event_id);
            handle_message(frame + 6, &message);
            trace_cause_pop(previous_cause);
            continue;
        }
        handle_message(frame + 6, &message);
    }
}

void cluster_init(void) {
    memset(peers, 0, sizeof(peers));
    memset(objects, 0, sizeof(objects));
    sequence = 1;
    heartbeat_tx_ok = 0;
    heartbeat_tx_fail = 0;
    heartbeat_rx = 0;
    link_ready = virtio_net_init() == 0;
    if (link_ready) {
        virtio_net_get_mac(local_mac);
        /* MAC ka last byte simple node ID hai; targets mein alag rakha hai. */
        local_id = local_mac[5] ? local_mac[5] : 1;
        console_printf("MESH: node %u ready (VirtIO-Net / EtherType 0x88B5)\n", local_id);
        serial_printf("MESH: node %u ready (VirtIO-Net / EtherType 0x88B5)\n", local_id);
    } else {
        console_write("MESH: offline (booted without a VirtIO-Net device)\n");
        serial_write("MESH: offline (booted without a VirtIO-Net device)\n");
    }
    last_heartbeat = 0;
}

void cluster_poll(void) {
    u64 now;
    struct cluster_message hello;
    if (!link_ready || trace_replay_active()) {
        return;
    }
    now = pit_ticks();
    if (now - last_heartbeat >= CLUSTER_HEARTBEAT_TICKS) {
        memset(&hello, 0, sizeof(hello));
        hello.type = CLUSTER_MSG_HELLO;
        hello.seq = sequence++;
        if (send_broadcast(&hello) == 0) {
            heartbeat_tx_ok++;
            last_heartbeat = now;
        } else {
            heartbeat_tx_fail++;
            /* Back off after a failed device send instead of spinning each shell poll. */
            last_heartbeat = now - (CLUSTER_HEARTBEAT_TICKS / 2);
        }
    }
    poll_frames();
    /* Naya packet poll ke andar aa sakta hai, isliye tick baad mein lo. */
    now = pit_ticks();
    for (u32 i = 0; i < CLUSTER_MAX_PEERS; ++i) {
        struct cluster_peer *peer = &peers[i];
        if (peer->used && peer->online && now >= peer->last_seen &&
            now - peer->last_seen > CLUSTER_PEER_TIMEOUT) {
            peer->online = 0;
            console_printf("[mesh] node %u heartbeat expired age=%lu ticks\n",
                           peer->id, now - peer->last_seen);
            serial_printf("[mesh] node %u heartbeat expired age=%lu ticks\n",
                          peer->id, now - peer->last_seen);
        }
    }
}

static u32 online_peer_count(void) {
    u32 count = 0;
    for (u32 i = 0; i < CLUSTER_MAX_PEERS; ++i) {
        if (peers[i].used && peers[i].online) {
            count++;
        }
    }
    return count;
}

static void print_status(void) {
    u64 now;
    cluster_poll();
    now = pit_ticks();
    console_printf("mesh link=%s local_node=%u peers_online=%u free_ram_kb=%lu cpu=1\n",
                   link_ready ? "up" : "offline", local_id, online_peer_count(), memory_free_bytes() / 1024);
    serial_printf("mesh link=%s local_node=%u peers_online=%u free_ram_kb=%lu cpu=1\n",
                  link_ready ? "up" : "offline", local_id, online_peer_count(), memory_free_bytes() / 1024);
    console_printf("  heartbeat tx_ok=%u tx_fail=%u rx=%u now_tick=%lu interval=%u timeout=%u\n",
                   heartbeat_tx_ok, heartbeat_tx_fail, heartbeat_rx, now,
                   CLUSTER_HEARTBEAT_TICKS, CLUSTER_PEER_TIMEOUT);
    serial_printf("  heartbeat tx_ok=%u tx_fail=%u rx=%u now_tick=%lu interval=%u timeout=%u\n",
                  heartbeat_tx_ok, heartbeat_tx_fail, heartbeat_rx, now,
                  CLUSTER_HEARTBEAT_TICKS, CLUSTER_PEER_TIMEOUT);
    for (u32 i = 0; i < CLUSTER_MAX_PEERS; ++i) {
        if (peers[i].used) {
            u64 age = now >= peers[i].last_seen ? now - peers[i].last_seen : 0;
            console_printf("  node=%u state=%s ram_kb=%u cpu=%u age_ticks=%lu mac=%x:%x:%x:%x:%x:%x\n",
                           peers[i].id, peers[i].online ? "ONLINE" : "STALE",
                           peers[i].ram_kb, peers[i].cpu_count, age,
                           peers[i].mac[0], peers[i].mac[1], peers[i].mac[2],
                           peers[i].mac[3], peers[i].mac[4], peers[i].mac[5]);
            serial_printf("  node=%u state=%s ram_kb=%u cpu=%u age_ticks=%lu mac=%x:%x:%x:%x:%x:%x\n",
                          peers[i].id, peers[i].online ? "ONLINE" : "STALE",
                          peers[i].ram_kb, peers[i].cpu_count, age,
                          peers[i].mac[0], peers[i].mac[1], peers[i].mac[2],
                          peers[i].mac[3], peers[i].mac[4], peers[i].mac[5]);
        }
    }
}

static int run_prime_job(u32 limit) {
    struct cluster_peer *workers[CLUSTER_MAX_PEERS];
    u32 participant_count = 1;
    u32 remote_count = 0;
    u32 job_id = sequence++;
    u32 span = limit > 2 ? limit - 2 : 0;
    u32 local_start;
    u32 local_end;
    u64 deadline;
    if (!link_ready) {
        cluster_println("cluster run: start both QEMU nodes with cluster-node1/cluster-node2 first");
        return -1;
    }
    if (limit < 3 || limit > 100000u) {
        cluster_println("usage: cluster run primes <limit: 3..100000>");
        return -1;
    }
    cluster_poll();
    for (u32 i = 0; i < CLUSTER_MAX_PEERS; ++i) {
        if (peers[i].used && peers[i].online && participant_count < CLUSTER_MAX_PEERS + 1) {
            workers[remote_count++] = &peers[i];
            participant_count++;
        }
    }
    active_job = job_id;
    job_pending = 0;
    job_sum = 0;
    job_active = 1;
    console_printf("[job %u] prime-count [2,%u) nodes=%u local=%u\n",
                   job_id, limit, participant_count, local_id);
    serial_printf("[job %u] prime-count [2,%u) nodes=%u local=%u\n",
                  job_id, limit, participant_count, local_id);
    for (u32 i = 0; i < participant_count; ++i) {
        u32 start = 2 + (span * i) / participant_count;
        u32 end = 2 + (span * (i + 1)) / participant_count;
        if (i == 0) {
            local_start = start;
            local_end = end;
        } else {
            struct cluster_message task;
            struct cluster_peer *peer = workers[i - 1];
            memset(&task, 0, sizeof(task));
            task.type = CLUSTER_MSG_PRIME_TASK;
            task.seq = job_id;
            task.start = start;
            task.end = end;
            if (send_to_peer(peer, &task) == 0) {
                job_pending++;
                console_printf("[job %u] dispatched [%u,%u) to node %u\n", job_id, start, end, peer->id);
                serial_printf("[job %u] dispatched [%u,%u) to node %u\n", job_id, start, end, peer->id);
            } else {
                console_printf("[job %u] send failed to node %u; range handled locally\n", job_id, peer->id);
                serial_printf("[job %u] send failed to node %u; range handled locally\n", job_id, peer->id);
                job_sum += count_primes(start, end);
            }
        }
    }
    job_sum += count_primes(local_start, local_end);
    job_total = job_sum;
    deadline = pit_ticks() + CLUSTER_JOB_TIMEOUT;
    while (job_pending && pit_ticks() < deadline) {
        cluster_poll();
        if (job_pending) {
            __asm__ volatile("hlt");
        }
    }
    job_active = 0;
    if (job_pending) {
        console_printf("[job %u] PARTIAL timeout missing=%u partial_count=%u\n", job_id, job_pending, job_total);
        serial_printf("[job %u] PARTIAL timeout missing=%u partial_count=%u\n", job_id, job_pending, job_total);
        return -1;
    }
    console_printf("[job %u] COMPLETE prime_count_below(%u)=%u contributors=%u verified=distributed-range-union\n",
                   job_id, limit, job_sum, participant_count);
    serial_printf("[job %u] COMPLETE prime_count_below(%u)=%u contributors=%u verified=distributed-range-union\n",
                  job_id, limit, job_sum, participant_count);
    return 0;
}

static int wait_for_kv(u64 timeout_ticks) {
    u64 deadline = pit_ticks() + timeout_ticks;
    while (kv_wait_pending && pit_ticks() < deadline) {
        cluster_poll();
        if (kv_wait_pending) {
            __asm__ volatile("hlt");
        }
    }
    kv_wait_active = 0;
    return kv_wait_pending == 0;
}

static int put_object(char *args) {
    char *key = args;
    char *value;
    u32 key_len;
    u32 value_len;
    struct cluster_message store;
    u32 targets = 0;
    while (*args && *args != ' ') args++;
    if (*args != ' ') return -1;
    *args++ = '\0';
    while (*args == ' ') args++;
    value = args;
    key_len = (u32)strlen(key);
    value_len = (u32)strlen(value);
    if (!key_len || key_len >= sizeof(store.key) || !value_len || value_len >= sizeof(store.value)) return -1;
    if (store_object(key, value) != 0) return -1;
    memset(&store, 0, sizeof(store));
    store.type = CLUSTER_MSG_STORE;
    store.seq = sequence++;
    store.key_len = (u8)key_len;
    store.value_len = (u8)value_len;
    memcpy(store.key, key, key_len);
    memcpy(store.value, value, value_len);
    kv_wait_seq = store.seq;
    kv_wait_pending = 0;
    for (u32 i = 0; i < CLUSTER_MAX_PEERS; ++i) {
        if (peers[i].used && peers[i].online && send_to_peer(&peers[i], &store) == 0) {
            kv_wait_pending++;
            targets++;
        }
    }
    kv_wait_active = 1;
    if (targets) wait_for_kv(CLUSTER_JOB_TIMEOUT);
    console_printf("object '%s' stored locally; replicas_acknowledged=%u requested=%u\n",
                   key, targets - kv_wait_pending, targets);
    serial_printf("object '%s' stored locally; replicas_acknowledged=%u requested=%u\n",
                  key, targets - kv_wait_pending, targets);
    return kv_wait_pending ? -1 : 0;
}

static int get_object(const char *key) {
    struct cluster_object *object = find_object(key);
    struct cluster_message request;
    u32 targets = 0;
    u32 key_len = (u32)strlen(key);
    if (object) {
        console_printf("object '%s' value='%s' source=local-ram\n", object->key, object->value);
        serial_printf("object '%s' value='%s' source=local-ram\n", object->key, object->value);
        return 0;
    }
    if (!link_ready || !key_len || key_len >= sizeof(request.key)) return -1;
    memset(&request, 0, sizeof(request));
    request.type = CLUSTER_MSG_GET;
    request.seq = sequence++;
    request.key_len = (u8)key_len;
    memcpy(request.key, key, key_len);
    kv_wait_seq = request.seq;
    kv_wait_pending = online_peer_count();
    kv_wait_active = 1;
    for (u32 i = 0; i < CLUSTER_MAX_PEERS; ++i) {
        if (peers[i].used && peers[i].online && send_to_peer(&peers[i], &request) == 0) targets++;
    }
    kv_wait_pending = targets;
    if (targets) wait_for_kv(100);
    object = find_object(key);
    if (object) {
        console_printf("object '%s' value='%s' source=peer-cache\n", object->key, object->value);
        serial_printf("object '%s' value='%s' source=peer-cache\n", object->key, object->value);
        return 0;
    }
    cluster_println("object not found on local node or peers");
    return -1;
}

static void print_objects(void) {
    u32 count = 0;
    console_printf("node %u RAM object cache:\n", local_id);
    serial_printf("node %u RAM object cache:\n", local_id);
    for (u32 i = 0; i < CLUSTER_MAX_OBJECTS; ++i) {
        if (objects[i].used) {
            count++;
            console_printf("  %s = %s\n", objects[i].key, objects[i].value);
            serial_printf("  %s = %s\n", objects[i].key, objects[i].value);
        }
    }
    if (!count) cluster_println("  (empty)");
    console_printf("local_free_ram_kb=%lu peer_count=%u storage=volatile-replicated-object-cache\n",
                   memory_free_bytes() / 1024, online_peer_count());
    serial_printf("local_free_ram_kb=%lu peer_count=%u storage=volatile-replicated-object-cache\n",
                  memory_free_bytes() / 1024, online_peer_count());
}

static int parse_u32_local(const char *s, u32 *out) {
    u32 value = 0;
    if (!s || !*s) return -1;
    while (*s >= '0' && *s <= '9') {
        value = value * 10 + (u32)(*s++ - '0');
    }
    if (*s) return -1;
    *out = value;
    return 0;
}

int cluster_command(const char *args) {
    char buffer[96];
    size_t len;
    u32 value;
    if (!args) return 0;
    while (*args == ' ') args++;
    len = strlen(args);
    if (len >= sizeof(buffer)) {
        cluster_println("cluster command too long");
        return 1;
    }
    memcpy(buffer, args, len + 1);
    if (strcmp(buffer, "status") == 0 || strcmp(buffer, "peers") == 0 || strcmp(buffer, "nodes") == 0) {
        print_status();
        return 1;
    }
    if (strcmp(buffer, "objects") == 0) {
        print_objects();
        return 1;
    }
    if (strncmp(buffer, "id ", 3) == 0) {
        if (parse_u32_local(buffer + 3, &value) != 0 || value == 0 || value > 255) {
            cluster_println("usage: cluster id <1..255>");
        } else {
            local_id = value;
            console_printf("mesh node identity set to %u; peers will learn it on the next heartbeat\n", local_id);
            serial_printf("mesh node identity set to %u; peers will learn it on the next heartbeat\n", local_id);
            last_heartbeat = 0;
        }
        return 1;
    }
    if (strncmp(buffer, "run primes ", 11) == 0) {
        if (parse_u32_local(buffer + 11, &value) != 0) {
            cluster_println("usage: cluster run primes <limit: 3..100000>");
        } else {
            run_prime_job(value);
        }
        return 1;
    }
    if (strncmp(buffer, "put ", 4) == 0) {
        if (!link_ready) {
            cluster_println("cluster put requires a QEMU VirtIO-Net mesh link");
        } else if (put_object(buffer + 4) != 0) {
            cluster_println("cluster put failed or one or more replicas did not acknowledge");
        }
        return 1;
    }
    if (strncmp(buffer, "get ", 4) == 0) {
        if (get_object(buffer + 4) != 0) {
            return 1;
        }
        return 1;
    }
    cluster_println("cluster commands: status | id <n> | run primes <limit> | put <key> <value> | get <key> | objects");
    return 1;
}
