#ifndef LIB_DS_SLOTINDEX_SLOTINDEX_H
#define LIB_DS_SLOTINDEX_SLOTINDEX_H

#include <stdint.h>

enum {
    SLOTINDEX_SLOTS = 65536,
    SLOTINDEX_NONE = SLOTINDEX_SLOTS,
    SLOTINDEX_BYTES = 524288
};

typedef struct slotindex {
    uint32_t first[SLOTINDEX_SLOTS];
    uint32_t after[SLOTINDEX_SLOTS];
} slotindex;

_Static_assert(sizeof(slotindex) == SLOTINDEX_BYTES, "an index is 524,288 bytes");

__attribute__((warn_unused_result)) uint32_t slotindex_of_number(uint32_t number);
__attribute__((warn_unused_result)) uint32_t slotindex_of_bytes(const unsigned char *bytes, uint32_t count);
__attribute__((warn_unused_result)) uint32_t slotindex_first(const slotindex *index, uint32_t bucket);
__attribute__((warn_unused_result)) uint32_t slotindex_next(const slotindex *index, uint32_t slot);
void slotindex_add(slotindex *index, uint32_t bucket, uint32_t slot);
void slotindex_drop(slotindex *index, uint32_t bucket, uint32_t slot);

#endif
