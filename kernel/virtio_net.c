#include "virtio_net.h"

#include "io.h"
#include "serial.h"
#include "string.h"

#define PCI_CONFIG_ADDRESS 0x0cf8
#define PCI_CONFIG_DATA 0x0cfc
#define PCI_VENDOR_VIRTIO 0x1af4
#define PCI_DEVICE_NET 0x1000

#define VNET_HOST_FEATURES 0
#define VNET_GUEST_FEATURES 4
#define VNET_QUEUE_PFN 8
#define VNET_QUEUE_SIZE 12
#define VNET_QUEUE_SELECT 14
#define VNET_QUEUE_NOTIFY 16
#define VNET_STATUS 18
#define VNET_CONFIG 20

#define VIRTIO_STATUS_ACK 1
#define VIRTIO_STATUS_DRIVER 2
#define VIRTIO_STATUS_DRIVER_OK 4
#define VIRTIO_STATUS_FEATURES_OK 8
#define VIRTIO_NET_F_MAC (1u << 5)
#define VIRTQ_SIZE 256
#define VIRTQ_ACTIVE_RX 8
#define VNET_HEADER_SIZE 10
#define VNET_FRAME_MAX 1514
#define VNET_BUFFER_SIZE (VNET_HEADER_SIZE + VNET_FRAME_MAX)
#define VNET_RING_BYTES 16384

#define VIRTQ_DESC_F_WRITE 2

struct virtq_desc {
    u64 addr;
    u32 len;
    u16 flags;
    u16 next;
} __attribute__((packed));

struct virtq_avail {
    volatile u16 flags;
    volatile u16 idx;
    volatile u16 ring[VIRTQ_SIZE];
} __attribute__((packed));

struct virtq_used_elem {
    u32 id;
    u32 len;
} __attribute__((packed));

struct virtq_used {
    volatile u16 flags;
    volatile u16 idx;
    struct virtq_used_elem ring[VIRTQ_SIZE];
} __attribute__((packed));

struct virtq {
    struct virtq_desc *desc;
    struct virtq_avail *avail;
    struct virtq_used *used;
    u16 size;
    u16 last_used;
};

static u16 io_base;
static int ready;
static u8 device_mac[6];
static struct virtq rxq;
static struct virtq txq;
static u8 rx_ring_mem[VNET_RING_BYTES] __attribute__((aligned(4096)));
static u8 tx_ring_mem[VNET_RING_BYTES] __attribute__((aligned(4096)));
static u8 rx_buffers[VIRTQ_ACTIVE_RX][VNET_BUFFER_SIZE] __attribute__((aligned(16)));
static u8 tx_buffer[VNET_BUFFER_SIZE] __attribute__((aligned(16)));

static u32 pci_read(u8 bus, u8 slot, u8 func, u8 offset) {
    u32 address = 0x80000000u | ((u32)bus << 16) | ((u32)slot << 11) |
                  ((u32)func << 8) | (offset & 0xfcu);
    outl(PCI_CONFIG_ADDRESS, address);
    return inl(PCI_CONFIG_DATA);
}

static int pci_find_legacy_net(void) {
    for (u16 bus = 0; bus < 4; ++bus) {
        for (u8 slot = 0; slot < 32; ++slot) {
            u32 id = pci_read((u8)bus, slot, 0, 0);
            if ((id & 0xffffu) == PCI_VENDOR_VIRTIO && (id >> 16) == PCI_DEVICE_NET) {
                u32 bar0 = pci_read((u8)bus, slot, 0, 0x10);
                u32 command_status = pci_read((u8)bus, slot, 0, 0x04);
                u16 command = (u16)command_status | 0x0005u; /* I/O space and bus mastering */
                if ((bar0 & 1u) == 0 || (bar0 & 0xffffu) == 0xffffu) {
                    return -1;
                }
                outl(PCI_CONFIG_ADDRESS, 0x80000000u | ((u32)bus << 16) |
                     ((u32)slot << 11) | 0x04u);
                outl(PCI_CONFIG_DATA, (command_status & 0xffff0000u) | command);
                io_base = (u16)(bar0 & ~3u);
                return 0;
            }
        }
    }
    return -1;
}

static u32 align_page(u32 value) {
    return (value + 4095u) & ~4095u;
}

static int virtq_setup(struct virtq *q, u16 index, u8 *ring_memory) {
    u32 avail_end;
    u32 used_offset;
    u32 ring_size;
    outw(io_base + VNET_QUEUE_SELECT, index);
    q->size = inw(io_base + VNET_QUEUE_SIZE);
    if (q->size == 0 || q->size > VIRTQ_SIZE ||
        (index == 0 && q->size < VIRTQ_ACTIVE_RX)) {
        return -1;
    }
    ring_size = align_page((u32)(sizeof(struct virtq_desc) * q->size) +
                           (u32)(sizeof(u16) * (3 + q->size)));
    used_offset = ring_size;
    if (used_offset + sizeof(struct virtq_used) > VNET_RING_BYTES) {
        return -1;
    }
    q->desc = (struct virtq_desc *)ring_memory;
    q->avail = (struct virtq_avail *)(ring_memory + sizeof(struct virtq_desc) * q->size);
    avail_end = (u32)((u8 *)q->avail - ring_memory) +
                (u32)(sizeof(u16) * (3 + q->size));
    if (used_offset < align_page(avail_end)) {
        used_offset = align_page(avail_end);
    }
    if (used_offset + 4 + (u32)sizeof(struct virtq_used_elem) * q->size > VNET_RING_BYTES) {
        return -1;
    }
    q->used = (struct virtq_used *)(ring_memory + used_offset);
    q->last_used = 0;
    memset(ring_memory, 0, VNET_RING_BYTES);
    outl(io_base + VNET_QUEUE_PFN, (u32)(u64)ring_memory >> 12);
    return 0;
}

static void queue_notify(u16 index) {
    __asm__ volatile("sfence" : : : "memory");
    outw(io_base + VNET_QUEUE_NOTIFY, index);
}

int virtio_net_init(void) {
    u32 host_features;
    u32 accepted_features;
    u8 status;
    if (ready) {
        return 0;
    }
    if (pci_find_legacy_net() != 0) {
        serial_write("VNET: no legacy VirtIO-Net PCI device; cluster link disabled\n");
        return -1;
    }

    outb(io_base + VNET_STATUS, 0);
    outb(io_base + VNET_STATUS, VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER);
    host_features = inl(io_base + VNET_HOST_FEATURES);
    accepted_features = host_features & VIRTIO_NET_F_MAC;
    outl(io_base + VNET_GUEST_FEATURES, accepted_features);
    outb(io_base + VNET_STATUS,
         VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER | VIRTIO_STATUS_FEATURES_OK);
    status = inb(io_base + VNET_STATUS);
    if ((status & VIRTIO_STATUS_FEATURES_OK) == 0) {
        outb(io_base + VNET_STATUS, 0);
        serial_write("VNET: device rejected the supported feature set\n");
        return -1;
    }
    for (u32 i = 0; i < 6; ++i) {
        device_mac[i] = inb(io_base + VNET_CONFIG + i);
    }
    if (virtq_setup(&rxq, 0, rx_ring_mem) != 0 ||
        virtq_setup(&txq, 1, tx_ring_mem) != 0) {
        outb(io_base + VNET_STATUS, 0);
        serial_write("VNET: unsupported queue layout\n");
        return -1;
    }

    for (u16 i = 0; i < VIRTQ_ACTIVE_RX; ++i) {
        rxq.desc[i].addr = (u64)&rx_buffers[i][0];
        rxq.desc[i].len = VNET_BUFFER_SIZE;
        rxq.desc[i].flags = VIRTQ_DESC_F_WRITE;
        rxq.avail->ring[i] = i;
    }
    rxq.avail->idx = VIRTQ_ACTIVE_RX;
    __asm__ volatile("sfence" : : : "memory");
    outw(io_base + VNET_QUEUE_SELECT, 1);
    outl(io_base + VNET_QUEUE_PFN, (u32)(u64)tx_ring_mem >> 12);
    outb(io_base + VNET_STATUS, VIRTIO_STATUS_ACK | VIRTIO_STATUS_DRIVER |
         VIRTIO_STATUS_FEATURES_OK | VIRTIO_STATUS_DRIVER_OK);
    status = inb(io_base + VNET_STATUS);
    if ((status & VIRTIO_STATUS_DRIVER_OK) == 0) {
        outb(io_base + VNET_STATUS, 0);
        serial_write("VNET: device failed to enter DRIVER_OK\n");
        return -1;
    }
    ready = 1;
    serial_printf("VNET: online mac=%x:%x:%x:%x:%x:%x rxq=%u txq=%u\n",
                  device_mac[0], device_mac[1], device_mac[2], device_mac[3],
                  device_mac[4], device_mac[5], rxq.size, txq.size);
    return 0;
}

int virtio_net_is_ready(void) {
    return ready;
}

void virtio_net_get_mac(u8 mac[6]) {
    if (!mac) {
        return;
    }
    memcpy(mac, device_mac, sizeof(device_mac));
}

int virtio_net_send(const u8 *frame, u32 len) {
    u16 used_before;
    u32 total_len;
    u32 spins = 0;
    if (!ready || !frame || len > VNET_FRAME_MAX) {
        return -1;
    }
    memset(tx_buffer, 0, VNET_HEADER_SIZE);
    memcpy(tx_buffer + VNET_HEADER_SIZE, frame, len);
    total_len = VNET_HEADER_SIZE + len;
    if (len < 60) {
        memset(tx_buffer + VNET_HEADER_SIZE + len, 0, 60 - len);
        total_len = VNET_HEADER_SIZE + 60;
    }
    txq.desc[0].addr = (u64)tx_buffer;
    txq.desc[0].len = total_len;
    txq.desc[0].flags = 0;
    used_before = txq.used->idx;
    txq.avail->ring[txq.avail->idx % txq.size] = 0;
    txq.avail->idx++;
    queue_notify(1);
    while (txq.used->idx == used_before && spins++ < 2000000u) {
        __asm__ volatile("pause");
    }
    return txq.used->idx == used_before ? -1 : 0;
}

int virtio_net_receive(u8 *frame, u32 capacity) {
    struct virtq_used_elem element;
    u32 frame_len;
    u32 copy_len;
    u16 slot;
    if (!ready || !frame || rxq.last_used == rxq.used->idx) {
        return 0;
    }
    __asm__ volatile("lfence" : : : "memory");
    element = rxq.used->ring[rxq.last_used % rxq.size];
    rxq.last_used++;
    if (element.id >= VIRTQ_ACTIVE_RX || element.len < VNET_HEADER_SIZE) {
        return -1;
    }
    frame_len = element.len - VNET_HEADER_SIZE;
    copy_len = frame_len < capacity ? frame_len : capacity;
    memcpy(frame, rx_buffers[element.id] + VNET_HEADER_SIZE, copy_len);
    /* Buffer mil gaya; abhi RX ring mein wapas daal do. */
    rxq.desc[element.id].addr = (u64)&rx_buffers[element.id][0];
    rxq.desc[element.id].len = VNET_BUFFER_SIZE;
    rxq.desc[element.id].flags = VIRTQ_DESC_F_WRITE;
    slot = rxq.avail->idx % rxq.size;
    rxq.avail->ring[slot] = (u16)element.id;
    rxq.avail->idx++;
    queue_notify(0);
    return (int)copy_len;
}
