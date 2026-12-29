#ifndef APPS_CLUB_FACE_WAITS_WAITS_H
#define APPS_CLUB_FACE_WAITS_WAITS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"

enum {
    WAITS_SHAPE = 1,
    WAITS_KEY_ID = 1,
    WAITS_KEY_TITLE = 2,
    WAITS_KEY_POSTS_COUNT = 3,
    WAITS_KEY_ARTICLES_COUNT = 4,
    WAITS_KEY_ARTICLES_MORE = 5,
    WAITS_KEY_TO_POSTS = 6,
    WAITS_KEY_TO_ARTICLES = 7
};

typedef struct waits_ask {
    const rows_data *articles;
    const rows_data *posts;
    bool articles_read;
    bool articles_cut;
    bool posts_read;
    uint8_t reserved[5];
} waits_ask;

extern const rows_table waits_table;

void waits_fill(rows *builder, const waits_ask *ask);

#endif
