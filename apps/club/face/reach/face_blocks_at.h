#ifndef APPS_CLUB_FACE_REACH_FACE_BLOCKS_AT_H
#define APPS_CLUB_FACE_REACH_FACE_BLOCKS_AT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/drawn/face_blocks.h"

__attribute__((warn_unused_result)) const screenblock_drawn *face_block_at(uint32_t index);
__attribute__((warn_unused_result)) bool face_viewer_gets_drawn(const screenblock_drawn *drawn);
__attribute__((warn_unused_result)) bool face_viewer_gets(const char *block);

#endif
