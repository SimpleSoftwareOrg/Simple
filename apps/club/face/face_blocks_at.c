#include "apps/club/face/face_blocks_at.h"

#include <stddef.h>

const screenblock_drawn *face_block_at(uint32_t index) {
    if (index < FACE_BLOCKS_1) return &face_blocks_1[index];
    return index < FACE_BLOCKS_ALL ? &face_blocks_2[index - FACE_BLOCKS_1] : NULL;
}
