#ifndef APPS_CLUB_FACE_REACH_FACE_BLOCKS_AT_H
#define APPS_CLUB_FACE_REACH_FACE_BLOCKS_AT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/drawn/face_blocks.h"

const screenblock_drawn *face_block_at(uint32_t index);
bool face_viewer_gets_drawn(const screenblock_drawn *drawn);
bool face_viewer_gets(const char *block);

#endif
