#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/house/cases/cases_due/src/cases_due_glue.h"

enum { MICROS = 1000000, DAY_S = 86400 };

typedef struct due_raise {
    uint16_t kind;
    const char *title;
} due_raise;

enum { RAISE_CASE_DUE, RAISE_BAN_STARTS, RAISE_BAN_ENDED };

static const due_raise raises[] = {
    [RAISE_CASE_DUE] = {NOTIFY_KIND_CASE_DUE, "A case action is due"},
    [RAISE_BAN_STARTS] = {NOTIFY_KIND_BAN_STARTS, "A door ban starts"},
    [RAISE_BAN_ENDED] = {NOTIFY_KIND_BAN_ENDED, "A door ban has ended"},
};

cases_due_dates cases_due_dates_at(uint32_t at_s) {
    return (cases_due_dates){.day = eutime_local_day(at_s, CASES_DUE_UTC_OFFSET_S), .night = eutime_night(at_s, CASES_DUE_UTC_OFFSET_S)};
}

uint32_t cases_due_wake_s(uint32_t at_s) {
    cases_due_dates now = cases_due_dates_at(at_s);
    int64_t midnight = eutime_local_to_utc(now.day + 1, 0, CASES_DUE_UTC_OFFSET_S);
    int64_t noon = eutime_night_start_utc(now.night + 1, CASES_DUE_UTC_OFFSET_S);
    int64_t next = midnight < noon ? midnight : noon;
    int64_t wait = next - (int64_t)at_s + CASES_DUE_AFTER_EDGE_S;
    if (wait <= 0) return CASES_DUE_UNKNOWN_WAIT_S;
    return core_at_most_u32((uint64_t)wait, DAY_S + CASES_DUE_AFTER_EDGE_S);
}

static void raise_one(ev_out *out, const due_raise *spec, int32_t date) {
    notify_raise event = {.kind = spec->kind, .night = date};
    uint16_t title = core_at_most_u16(strlen(spec->title), NOTIFY_TITLE_MAX);
    unsigned char *tail = NULL;
    event.title_bytes = title;
    memcpy(event.subject, &date, sizeof date);
    tail = cases_due_emit_notify_raise(out, &event, title);
    if (tail == NULL) return;
    memcpy(tail, spec->title, title);
    ev_commit(out);
}

static void raise_all(ev_out *out, const cases_due_world *world, cases_due_dates from, cases_due_dates now) {
    cases_due_counts counts = cases_due_count(world, from, now);
    if (counts.due > 0u) raise_one(out, &raises[RAISE_CASE_DUE], now.day);
    if (counts.starts > 0u) raise_one(out, &raises[RAISE_BAN_STARTS], now.night);
    if (counts.ends > 0u) raise_one(out, &raises[RAISE_BAN_ENDED], now.night);
}

static cases_due_dates ticked(const cases_due_book *book, cases_due_dates now) {
    return (cases_due_dates){.day = book->last_day == 0 ? now.day - 1 : book->last_day,
                             .night = book->last_night == 0 ? now.night - 1 : book->last_night};
}

static uint32_t wall_s(const ev_head *head) {
    uint32_t seconds = 0;
    if (!ev_time_known(head) || head->time_us < (int64_t)MICROS) return 0;
    return core_narrow_u32((uint64_t)(head->time_us / MICROS), &seconds) ? seconds : 0u;
}

void cases_due_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const cases_due_book *book = cases_due_read_book(view);
    cases_due_world world = {.book = cases_due_read_cases(view), .people = cases_due_read_people(view),
                             .actions = cases_due_read_actions(view)};
    uint32_t now_s = wall_s(head);
    cases_due_dates now = cases_due_dates_at(now_s);
    clockwake_need need = {.seconds = now_s == 0u ? CASES_DUE_UNKNOWN_WAIT_S : cases_due_wake_s(now_s)};
    if (now_s != 0u && book != NULL && world.book != NULL && world.people != NULL && world.actions != NULL) {
        raise_all(out, &world, ticked(book, now), now);
    }
    clockwake_after_tick(out, CASES_CLOCK_WAKE, need, event);
}

void cases_due_book_on_tick(cases_due_book *state, const ev_head *head, const clock_tick *event) {
    uint32_t now_s = wall_s(head);
    cases_due_dates now = cases_due_dates_at(now_s);
    (void)event;
    if (now_s != 0u) state->last_day = now.day;
    if (now_s != 0u) state->last_night = now.night;
    if (state->ticks < UINT32_MAX) state->ticks++;
}

void cases_due_book_on_raise(cases_due_book *state, const ev_head *head, const notify_raise *event) {
    (void)head;
    (void)event;
    if (state->raised < UINT32_MAX) state->raised++;
}
