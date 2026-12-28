#ifndef APPS_CLUB_FACE_WAITS_WAITS_H
#define APPS_CLUB_FACE_WAITS_WAITS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"

enum { WAITS_SHAPE_OUTER = 1, WAITS_SHAPE_ROW = 2, WAITS_SHAPE_POST = 3 };

typedef struct waits_ask {
    const rows_data *articles;
    const rows_data *posts;
    bool articles_read;
    bool articles_cut;
    bool posts_read;
    bool posts_cut;
    uint8_t reserved[4];
} waits_ask;

extern const rows_table waits_table;

void waits_fill(rows *builder, const waits_ask *ask);

#endif
