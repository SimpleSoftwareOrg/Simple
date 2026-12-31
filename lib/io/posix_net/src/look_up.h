#ifndef LIB_IO_POSIX_NET_SRC_LOOK_UP_H
#define LIB_IO_POSIX_NET_SRC_LOOK_UP_H

#include <stdbool.h>
#include <stdint.h>

enum { PNET_SHORT_MS = 5000, PNET_SHORT_S = 2 };

typedef struct pnet_look_up_times {
    uint64_t options;
    int32_t seconds;
    int32_t rounds;
} pnet_look_up_times;

void pnet_look_up_most(uint64_t left_ms);
__attribute__((warn_unused_result)) bool pnet_look_up_is_short(void);
void pnet_look_up_begins(pnet_look_up_times *before);
void pnet_look_up_ends(const pnet_look_up_times *before);

#endif
