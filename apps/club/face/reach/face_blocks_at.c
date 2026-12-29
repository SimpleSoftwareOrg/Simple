#include "apps/club/face/reach/face_blocks_at.h"

#include <stddef.h>
#include <string.h>

#include "systems/front/system/front_needs.h"

typedef struct blocks_file {
    const screenblock_drawn *drawn;
    uint32_t count;
} blocks_file;

static const blocks_file blocks_files[] = {
    {face_blocks_1, FACE_BLOCKS_1}, {face_blocks_2, FACE_BLOCKS_2}, {face_blocks_3, FACE_BLOCKS_3},
    {face_blocks_4, FACE_BLOCKS_4}, {face_blocks_5, FACE_BLOCKS_5}, {face_blocks_6, FACE_BLOCKS_6},
    {face_blocks_7, FACE_BLOCKS_7}, {face_blocks_8, FACE_BLOCKS_8}, {face_blocks_9, FACE_BLOCKS_9},
};

const screenblock_drawn *face_block_at(uint32_t index) {
    uint32_t left = index;
    for (size_t file = 0; file < sizeof blocks_files / sizeof *blocks_files; file++) {
        if (left < blocks_files[file].count) return &blocks_files[file].drawn[left];
        left -= blocks_files[file].count;
    }
    return NULL;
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
