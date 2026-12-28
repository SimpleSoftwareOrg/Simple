#include "apps/club/face/joins/face_joins.h"

#include "lib/view/screenblock/screenblock_drawn.h"

enum { JOIN_NIGHT = 0, JOIN_RUNNING = 1, JOIN_TONIGHT_MINE = 2, JOIN_PLAN_MINE = 1 };

static uint8_t join_state(const screenblock_joining *joining, uint32_t place) {
    return joining->read[place] ? NIGHT_READ : NIGHT_FAILED;
}

void face_join_tonight(rows *builder, const void *subject) {
    const screenblock_joining *joining = subject;
    night_ask ask = {.calendar = &joining->sources[JOIN_NIGHT], .shifts = &joining->sources[JOIN_TONIGHT_MINE],
                     .running = &joining->sources[JOIN_RUNNING], .lead_now_utc = joining->now_utc,
                     .calendar_state = join_state(joining, JOIN_NIGHT),
                     .shifts_state = join_state(joining, JOIN_TONIGHT_MINE),
                     .running_state = join_state(joining, JOIN_RUNNING), .has_lead_now = true};
    night_fill(builder, &ask);
}

void face_join_night_plan(rows *builder, const void *subject) {
    const screenblock_joining *joining = subject;
    night_ask ask = {.calendar = &joining->sources[JOIN_NIGHT], .shifts = &joining->sources[JOIN_PLAN_MINE],
                     .lead_now_utc = joining->now_utc, .calendar_state = join_state(joining, JOIN_NIGHT),
                     .shifts_state = join_state(joining, JOIN_PLAN_MINE), .one_night = true, .has_lead_now = true};
    night_fill(builder, &ask);
}

void face_join_my_shifts(rows *builder, const void *subject) {
    const screenblock_joining *joining = subject;
    mine_fill(builder, &joining->sources[0]);
}
