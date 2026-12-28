#ifndef APPS_CLUB_FACE_NIGHT_NIGHT_H
#define APPS_CLUB_FACE_NIGHT_NIGHT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { NIGHT_READ = 1, NIGHT_FAILED = 2, NIGHT_NOT_FOR_YOU = 3, NIGHT_NOT_ASKED = 0 };

typedef struct night_ask {
    const rows_data *calendar;
    const rows_data *shifts;
    const rows_data *running;
    int64_t now_utc;
    uint8_t calendar_state;
    uint8_t shifts_state;
    uint8_t running_state;
    bool one_night;
    bool has_now;
    uint8_t reserved[3];
} night_ask;

extern const rows_table night_table;
extern const rows_table night_plan_table;

const venue_calendar_entry *night_title_pick(const venue_calendar_entry *const *events, size_t count, int64_t now_utc);
void night_fill(rows *builder, const night_ask *ask);
bool night_join(const night_ask *ask, unsigned char *place, uint32_t capacity, uint32_t *bytes);

#endif
