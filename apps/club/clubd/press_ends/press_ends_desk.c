#include "apps/club/clubd/press_ends/press_ends_desk.h"
#include "lib/base/core/narrow.h"

#include <string.h>

static const clubd_press_family ends_families[] = {CLUBD_PRESS_KNOWHOW, CLUBD_PRESS_POSTING, CLUBD_PRESS_NOTIFICATIONS, CLUBD_PRESS_MONEY,
                                                   CLUBD_PRESS_SCREENS, CLUBD_PRESS_SALES};
_Static_assert(sizeof ends_families / sizeof *ends_families == CLUBD_PRESS_COUNT, "every family of presses is asked for");

static core_str_t ends_audience(const press_ends_desk *desk) {
    return desk->ports->audience(desk->ports->context);
}

bool press_ends_marked(const press_ends_desk *desk, uint32_t person, const uint8_t *who) {
    return desk->ports != NULL && press_ends_is_mark_of(ends_audience(desk), person, who);
}

bool press_ends_me(const press_ends_desk *desk, uint32_t person, core_buf_t *signs) {
    return desk->ports != NULL && press_ends_signs(ends_audience(desk), person, signs);
}

static const void *ends_state(void *context, const char *name, size_t bytes) {
    const press_ends_desk *desk = context;
    return desk->host.state(desk->ports, name, bytes);
}

static face_day_ask ends_asker(const press_ends_desk *desk, const pageserve_ask *ask) {
    may_person rights;
    if (ask->person.standing != PAGESERVE_KNOWN || !desk->host.rights(desk->ports, ask->person.number, &rights)) {
        return (face_day_ask){.now_utc = ask->now_utc};
    }
    return (face_day_ask){.person = rights.person, .owner = (rights.flags & MAY_IS_OWNER) != 0, .now_utc = ask->now_utc};
}

static bool ends_any_press_on(const press_ends_desk *desk) {
    for (size_t place = 0; place < CLUBD_PRESS_COUNT; place++) {
        if (desk->host.is_on(desk->host.context, ends_families[place])) return true;
    }
    return false;
}

void press_ends_begin(press_ends_desk *desk, press_ends_seat *seat, const pageserve_ask *ask) {
    core_buf_t out;
    seat->bytes = 0;
    if (desk->ports == NULL || !core_buf_init(&out, seat->text, sizeof seat->text)) return;
    const press_ends_from from = {.book = clubd_press_desk_book(desk->press),
                                  .days = {.context = desk, .state = ends_state, .scratch = desk->scratch},
                                  .audience = ends_audience(desk), .is_off = desk->host.is_off,
                                  .closed = desk->host.context, .press_on = ends_any_press_on(desk)};
    const face_day_ask asker = ends_asker(desk, ask);
    press_ends_write(&out, &from, ask->was, &asker);
    if (!core_buf_overflow(&out)) seat->bytes = core_at_most_u32(core_buf_len(&out), sizeof seat->text);
}

pageserve_step press_ends_finish(const press_ends_seat *seat, pageserve_step step, core_buf_t *lines) {
    core_str_t ends = {.ptr = seat->text, .len = seat->bytes};
    if (step != PAGESERVE_DONE) return step;
    if (!press_ends_fit(lines, PAGESERVE_TEXT_BYTES - 1u, ends)) ends = press_ends_person(ends);
    if (press_ends_fit(lines, PAGESERVE_TEXT_BYTES - 1u, ends)) press_ends_splice(lines, ends);
    return step;
}
