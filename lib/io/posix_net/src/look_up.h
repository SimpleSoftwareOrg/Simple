#ifndef LIB_IO_POSIX_NET_SRC_LOOK_UP_H
#define LIB_IO_POSIX_NET_SRC_LOOK_UP_H

#include <stdint.h>

typedef struct pnet_look_up_times {
    uint64_t options;
    int32_t seconds;
    int32_t rounds;
} pnet_look_up_times;

void pnet_look_up_most(uint64_t left_ms);
void pnet_look_up_begins(pnet_look_up_times *before);
void pnet_look_up_ends(const pnet_look_up_times *before);

#endif
