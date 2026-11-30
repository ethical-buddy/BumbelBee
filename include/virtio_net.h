#ifndef VIRTIO_NET_H
#define VIRTIO_NET_H

#include "types.h"

int virtio_net_init(void);
int virtio_net_is_ready(void);
int virtio_net_send(const u8 *frame, u32 len);
int virtio_net_receive(u8 *frame, u32 capacity);
void virtio_net_get_mac(u8 mac[6]);

#endif
