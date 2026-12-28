#ifndef APPS_CLUB_FACE_SOLD_FACE_SOLD_H
#define APPS_CLUB_FACE_SOLD_FACE_SOLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/trade/mix/mix_attend/mix_attend_sheets.h"
#include "systems/trade/mix/mix_views/mix_views_sheets.h"

typedef struct face_sold_ask {
    void *context;
    const void *(*state)(void *context, const char *name, size_t bytes);
    unsigned char *place;
    uint32_t capacity;
    uint32_t *bytes;
    int32_t night;
} face_sold_ask;

bool face_sold_known(const face_sold_ask *ask);
bool face_sold_bar(const face_sold_ask *ask, mix_views_bar_scratch *scratch);
bool face_sold_door(const face_sold_ask *ask, mix_attend_door_scratch *scratch);

#endif
