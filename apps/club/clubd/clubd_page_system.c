#include "apps/club/clubd/clubd_page_system.h"

#include <stddef.h>

#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/face/face_collect_system.h"
#include "systems/front/system/front_table.h"

static const char SYSTEM_PAGE[] = "system";

static void system_put_page(core_str_t name, core_buf_t *title) {
    char room[PAGESERVE_NAME_BYTES + 1];
    core_buf_t text;
    const pageaddress_row *row;
    CORE_BUF_START(&text, room);
    core_buf_put_str(&text, name);
    row = core_buf_overflow(&text) ? NULL : clubd_plan_row(core_buf_cstr(&text));
    if (row != NULL && row->title != NULL) core_buf_put_str(title, core_str_from_cstr(row->title));
}

static void system_put_action(core_str_t action, core_buf_t *title) {
    for (size_t place = 0; place < action.len; place++) core_buf_put_char(title, action.ptr[place] == '_' ? ' ' : action.ptr[place]);
}

static void system_title(uint8_t kind, core_str_t name, core_buf_t *title) {
    core_str_t family = {0};
    core_str_t action = {0};
    if (kind == TIMEROW_PAGE) system_put_page(name, title);
    if (kind == TIMEROW_PAGE || !core_str_split_once(name, core_str_from_cstr("."), &family, &action)) return;
    for (size_t index = 0; index < FRONT_FAMILIES; index++) {
        if (!core_str_eq(family, core_str_from_cstr(front_families[index].name))) continue;
        core_buf_put_str(title, core_str_from_cstr(front_families[index].title));
        core_buf_put_str(title, core_str_from_cstr(", "));
        system_put_action(action, title);
        return;
    }
}

static clubd_figures_ask system_ask(const root_memory *memory, int64_t now_utc) {
    const reqtime *times = &memory->times.times;
    return (clubd_figures_ask){.sums = &times->follow.sums,
                               .alarms = clubd_page_state(memory, "notify.watch", sizeof(watchbook_state)),
                               .outside = clubd_page_state(memory, "outside.status", sizeof(outside_status_status)),
                               .rooms = clubd_watch_rooms_of(),
                               .title = system_title,
                               .own_page = core_str_from_cstr(SYSTEM_PAGE),
                               .now_utc = now_utc,
                               .sums_known = memory->times.running && reqtime_caught_up(times)};
}

void clubd_page_system_told(clubd_page_system *held, const root_memory *memory, face_day_ask *ask) {
    if (memory == NULL || !face_shows_system(ask)) return;
    ask->system = &held->figures.facts;
    if (held->taken_utc == ask->now_utc && held->requests == memory->times.times.follow.sums.requests) return;
    const clubd_figures_ask figures = system_ask(memory, ask->now_utc);
    clubd_figures_take(&held->figures, &figures);
    held->taken_utc = ask->now_utc;
    held->requests = memory->times.times.follow.sums.requests;
}
