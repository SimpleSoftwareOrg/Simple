#ifndef APPS_CLUB_FACE_DRAWN_FACE_BLOCKS_H
#define APPS_CLUB_FACE_DRAWN_FACE_BLOCKS_H

#include "lib/view/screenblock/screenblock_drawn.h"

enum {
    FACE_BLOCKS_1 = 10,
    FACE_BLOCKS_2 = 11,
    FACE_BLOCKS_3 = 5,
    FACE_BLOCKS_4 = 7,
    FACE_BLOCKS_5 = 2,
    FACE_BLOCKS_ALL = FACE_BLOCKS_1 + FACE_BLOCKS_2 + FACE_BLOCKS_3 + FACE_BLOCKS_4 + FACE_BLOCKS_5,
};

extern const screenblock_drawn face_blocks_1[FACE_BLOCKS_1];
extern const screenblock_drawn face_blocks_2[FACE_BLOCKS_2];
extern const screenblock_drawn face_blocks_3[FACE_BLOCKS_3];
extern const screenblock_drawn face_blocks_4[FACE_BLOCKS_4];
extern const screenblock_drawn face_blocks_5[FACE_BLOCKS_5];

#endif
