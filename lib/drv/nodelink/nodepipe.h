#ifndef LIB_DRV_NODELINK_NODEPIPE_H
#define LIB_DRV_NODELINK_NODEPIPE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/nodeframe/nodeframe.h"

typedef struct nodepipe {
    _Alignas(8) unsigned char bytes[NODEFRAME_MOST_BYTES];
    uint32_t have;
} nodepipe;

__attribute__((warn_unused_result)) bool nodepipe_add(nodepipe *pipe, const unsigned char *bytes, uint32_t len, uint32_t *used);
__attribute__((warn_unused_result)) const unsigned char *nodepipe_frame(const nodepipe *pipe, uint32_t *len);
void nodepipe_next(nodepipe *pipe);

#endif
