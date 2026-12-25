#ifndef APPS_CLUB_FACE_NIGHT_NIGHT_H
#define APPS_CLUB_FACE_NIGHT_NIGHT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"

enum { NIGHT_READ = 1, NIGHT_FAILED = 2, NIGHT_NOT_FOR_YOU = 3 };

typedef struct night_ask {
    const rows_data *calendar;
    const rows_data *shifts;
    uint8_t calendar_state;
    uint8_t shifts_state;
    bool one_night;
    uint8_t reserved[5];
} night_ask;

extern const rows_table night_table;

bool night_join(const night_ask *ask, unsigned char *place, uint32_t capacity, uint32_t *bytes);

#endif
