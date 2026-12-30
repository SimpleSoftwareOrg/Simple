#include "apps/club/clubd/press_ends/press_ends_desk.h"

#include <string.h>

typedef struct ends_desk {
    const press_ends_host *host;
    const root_memory *memory;
    face_day_scratch *scratch;
} ends_desk;

static ends_desk ends_place;

static const clubd_press_family ends_families[] = {CLUBD_PRESS_KNOWHOW, CLUBD_PRESS_POSTING, CLUBD_PRESS_NOTIFICATIONS, CLUBD_PRESS_MONEY,
                                                   CLUBD_PRESS_SCREENS};
_Static_assert(sizeof ends_families / sizeof *ends_families == CLUBD_PRESS_COUNT, "every family of presses is asked for");

void press_ends_told(const press_ends_host *host, const root_memory *memory, face_day_scratch *scratch) {
    ends_place = (ends_desk){.host = host, .memory = memory, .scratch = scratch};
}

static core_str_t ends_audience(void) {
    return ends_place.memory->pages.server.config.signin.site.token.audience;
}

bool press_ends_marked(const pageserve_press *press) {
    return ends_place.memory != NULL && press_ends_is_mark_of(ends_audience(), press->person.number, press->who);
}

static const void *ends_state(void *context, const char *name, size_t bytes) {
    const ends_desk *desk = context;
    return desk->host->state(desk->memory, name, bytes);
}

static face_day_ask ends_asker(const pageserve_ask *ask) {
    may_person rights;
    if (ask->person.standing != PAGESERVE_KNOWN || !ends_place.host->rights(ends_place.memory, ask->person.number, &rights)) {
        return (face_day_ask){.now_utc = ask->now_utc};
    }
    return (face_day_ask){.person = rights.person, .owner = (rights.flags & MAY_IS_OWNER) != 0, .now_utc = ask->now_utc};
}

static bool ends_any_press_on(void) {
    const press_ends_host *host = ends_place.host;
    for (size_t place = 0; place < CLUBD_PRESS_COUNT; place++) {
        if (host->is_on(ends_families[place])) return true;
    }
    return false;
}

void press_ends_begin(press_ends_seat *seat, const pageserve_ask *ask) {
    core_buf_t out;
    seat->bytes = 0;
    if (ends_place.memory == NULL || !core_buf_init(&out, seat->text, sizeof seat->text)) return;
    const press_ends_from from = {.book = clubd_press_book(),
                                  .days = {.context = &ends_place, .state = ends_state, .scratch = ends_place.scratch},
                                  .audience = ends_audience(), .is_off = ends_place.host->is_off, .press_on = ends_any_press_on()};
    const face_day_ask asker = ends_asker(ask);
    press_ends_write(&out, &from, ask->was, &asker);
    if (!core_buf_overflow(&out)) seat->bytes = core_buf_len(&out) & UINT32_MAX;
}

pageserve_step press_ends_finish(const press_ends_seat *seat, pageserve_step step, core_buf_t *lines) {
    const core_str_t ends = {.ptr = seat->text, .len = seat->bytes};
    if (step == PAGESERVE_DONE && press_ends_fit(lines, PAGESERVE_TEXT_BYTES - 1u, ends)) press_ends_splice(lines, ends);
    return step;
}
