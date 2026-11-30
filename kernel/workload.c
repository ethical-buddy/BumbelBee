#include "console.h"
#include "memory.h"
#include "netfs.h"
#include "sched.h"
#include "serial.h"
#include "trace.h"
#include "workload.h"

static volatile u32 active_workloads;

static void lifecycle_child(void *arg) {
    u64 slot = (u64)arg;
    for (u32 i = 0; i < 4; ++i) {
        trace_record(TRACE_EVENT_WORKLOAD, sched_current_pid(), 0x5000 + slot, i);
        sched_yield();
    }
    console_printf("lifecycle child exit pid=%u slot=%lu\n", sched_current_pid(), slot);
    serial_printf("lifecycle child exit pid=%u slot=%lu\n", sched_current_pid(), slot);
    active_workloads--;
}

static void attack_task(void *arg) {
    (void)arg;
    for (u32 i = 0; i < 16; ++i) {
        trace_record(TRACE_EVENT_WORKLOAD, sched_current_pid(), 0x1000 + i, 0x2000 + i * 4);
        sched_yield();
    }
    console_printf("attack_sim task complete pid=%u\n", sched_current_pid());
    serial_printf("attack_sim task complete pid=%u\n", sched_current_pid());
    active_workloads--;
}

static void sysload_task(void *arg) {
    u64 slot = (u64)arg;
    for (u32 i = 0; i < 32; ++i) {
        trace_record(TRACE_EVENT_SCHED, sched_current_pid(), slot * 1000 + i, memory_used_bytes());
        sched_yield();
    }
    console_printf("sysload worker done pid=%u slot=%lu\n", sched_current_pid(), slot);
    serial_printf("sysload worker done pid=%u slot=%lu\n", sched_current_pid(), slot);
    active_workloads--;
}

static void netburst_task(void *arg) {
    struct netfs_stats before;
    struct netfs_stats after;
    (void)arg;
    netfs_get_stats(&before);
    for (u32 i = 0; i < 12; ++i) {
        char payload[12] = {'b', 'b', '-', 'f', 'r', 'a', 'm', 'e', '-', '0', '0', '\0'};
        payload[9] = (char)('0' + (i / 10));
        payload[10] = (char)('0' + (i % 10));
        trace_record(TRACE_EVENT_WORKLOAD, sched_current_pid(), 0x6000 + i, i);
        if (netfs_write_path("/net/tx", payload) == 0) {
            netfs_flush_tx();
        }
        sched_yield();
    }
    netfs_get_stats(&after);
    console_printf("netburst complete pid=%u tx=%lu rx=%lu injected_drops=%lu\n",
                   sched_current_pid(), after.tx_packets - before.tx_packets,
                   after.rx_packets - before.rx_packets,
                   after.fault_dropped_packets - before.fault_dropped_packets);
    serial_printf("netburst complete pid=%u tx=%lu rx=%lu injected_drops=%lu\n",
                  sched_current_pid(), after.tx_packets - before.tx_packets,
                  after.rx_packets - before.rx_packets,
                  after.fault_dropped_packets - before.fault_dropped_packets);
    netfs_fault_end_experiment();
    active_workloads--;
}

void workload_attack_sim(void) {
    int pid = sched_spawn("attack_sim", attack_task, NULL);
    console_printf("attack_sim spawned pid=%u\n", pid);
    serial_printf("attack_sim spawned pid=%u\n", pid);
    if (pid > 0) {
        active_workloads++;
    }
}

void workload_sysload(void) {
    for (u64 i = 0; i < 3; ++i) {
        int pid = sched_spawn("sysload", sysload_task, (void *)i);
        console_printf("sysload spawned pid=%u worker=%lu\n", pid, i);
        serial_printf("sysload spawned pid=%u worker=%lu\n", pid, i);
        if (pid > 0) {
            active_workloads++;
        }
    }
}

void workload_lifecycle_test(void) {
    for (u64 i = 0; i < 3; ++i) {
        {
            int pid = sched_spawn("life-child", lifecycle_child, (void *)i);
            console_printf("lifecycle child spawned pid=%u slot=%lu\n", pid, i);
            serial_printf("lifecycle child spawned pid=%u slot=%lu\n", pid, i);
            if (pid > 0) {
                active_workloads++;
            }
        }
    }
}

void workload_netburst(void) {
    int pid;
    netfs_fault_begin_experiment();
    netfs_fault_record_config();
    pid = sched_spawn("netburst", netburst_task, NULL);
    if (pid < 0) {
        netfs_fault_end_experiment();
        console_write("netburst failed: no task slot\n");
        serial_write("netburst failed: no task slot\n");
        return;
    }
    active_workloads++;
    console_printf("netburst spawned pid=%u packets=12\n", pid);
    serial_printf("netburst spawned pid=%u packets=12\n", pid);
}

int workload_run_profile(u32 profile_id) {
    switch (profile_id) {
    case WORKLOAD_PROFILE_ATTACK:
        workload_attack_sim();
        return 0;
    case WORKLOAD_PROFILE_SYSLOAD:
        workload_sysload();
        return 0;
    case WORKLOAD_PROFILE_LIFECYCLE:
        workload_lifecycle_test();
        return 0;
    case WORKLOAD_PROFILE_NETBURST:
        workload_netburst();
        return 0;
    default:
        return -1;
    }
}

int workload_has_active(void) {
    return active_workloads != 0;
}

const char *workload_profile_name(u32 profile_id) {
    switch (profile_id) {
    case WORKLOAD_PROFILE_ATTACK:
        return "attack";
    case WORKLOAD_PROFILE_SYSLOAD:
        return "sysload";
    case WORKLOAD_PROFILE_LIFECYCLE:
        return "lifecycle";
    case WORKLOAD_PROFILE_NETBURST:
        return "netburst";
    default:
        return "none";
    }
}
