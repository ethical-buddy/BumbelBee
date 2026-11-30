#ifndef CLUSTER_H
#define CLUSTER_H

#include "types.h"

void cluster_init(void);
void cluster_poll(void);
int cluster_command(const char *args);

#endif
