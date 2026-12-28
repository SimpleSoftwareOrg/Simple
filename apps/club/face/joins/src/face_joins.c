#include "apps/club/face/joins/face_joins.h"

#include "lib/view/screenblock/screenblock_drawn.h"

enum { JOIN_NIGHT = 0, JOIN_RUNNING = 1, JOIN_TONIGHT_MINE = 2, JOIN_PLAN_MINE = 1, JOIN_COMING = 0, JOIN_PAST = 1, JOIN_DUE = 2 };

static uint8_t join_state(const screenblock_joining *joining, uint32_t place) {
    return joining->read[place] ? NIGHT_READ : NIGHT_FAILED;
}

static uint8_t join_month_state(const screenblock_joining *joining, uint32_t place) {
    return joining->read[place] ? MONTH_READ : MONTH_FAILED;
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

void face_join_month(rows *builder, const void *subject) {
    const screenblock_joining *joining = subject;
    month_ask ask = {.coming = &joining->sources[JOIN_COMING], .past = &joining->sources[JOIN_PAST],
                     .due = &joining->sources[JOIN_DUE],
                     .now_utc = joining->now_utc, .coming_cut = joining->cut[JOIN_COMING], .past_cut = joining->cut[JOIN_PAST],
                     .coming_state = join_month_state(joining, JOIN_COMING),
                     .past_state = join_month_state(joining, JOIN_PAST),
                     .due_state = joining->read[JOIN_DUE] ? MONTH_READ : MONTH_NOT_ASKED};
    month_fill(builder, &ask);
}

void face_join_reading(rows *builder, const void *subject) {
    const screenblock_joining *joining = subject;
    if (joining->read[0]) reading_fill(builder, &joining->sources[0], joining->cut[0]);
}

void face_join_waits(rows *builder, const void *subject) {
    const screenblock_joining *joining = subject;
    waits_ask ask = {.articles = &joining->sources[0], .posts = &joining->sources[1],
                     .articles_read = joining->read[0], .articles_cut = joining->cut[0],
                     .posts_read = joining->read[1], .posts_cut = joining->cut[1]};
    waits_fill(builder, &ask);
}

void face_join_next_shift(rows *builder, const void *subject) {
    const screenblock_joining *joining = subject;
    if (!joining->read[0]) return;
    mine_next_fill(builder, &joining->sources[0], joining->now_utc);
}
