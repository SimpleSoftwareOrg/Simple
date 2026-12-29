#include "apps/club/face/reach/face_blocks_at.h"

#include <stddef.h>
#include <string.h>

#include "systems/front/system/front_needs.h"

const screenblock_drawn *face_block_at(uint32_t index) {
    if (index < FACE_BLOCKS_1) return &face_blocks_1[index];
    if (index < FACE_BLOCKS_1 + FACE_BLOCKS_2) return &face_blocks_2[index - FACE_BLOCKS_1];
    if (index < FACE_BLOCKS_1 + FACE_BLOCKS_2 + FACE_BLOCKS_3) return &face_blocks_3[index - FACE_BLOCKS_1 - FACE_BLOCKS_2];
    return index < FACE_BLOCKS_ALL ? &face_blocks_4[index - FACE_BLOCKS_1 - FACE_BLOCKS_2 - FACE_BLOCKS_3] : NULL;
}

static bool viewer_reads(const face_look *look) {
    if (look == NULL || look->read == NULL) return false;
    for (size_t index = 0; index < front_needs.viewer_count; index++) {
        if (strcmp(front_needs.viewer[index], look->read) == 0) return true;
    }
    return false;
}

bool face_viewer_gets_drawn(const screenblock_drawn *drawn) {
    if (drawn == NULL) return false;
    for (uint32_t index = 0; index < drawn->source_count; index++) {
        if (!drawn->sources[index].extra && !viewer_reads(drawn->sources[index].look)) return false;
    }
    return true;
}

bool face_viewer_gets(const char *block) {
    for (uint32_t index = 0; index < FACE_BLOCKS_ALL; index++) {
        const screenblock_drawn *drawn = face_block_at(index);
        if (strcmp(drawn->name, block) == 0) return face_viewer_gets_drawn(drawn);
    }
    return false;
}
