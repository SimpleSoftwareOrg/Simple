#include "apps/club/clubd/system/clubd_page_system.h"

#include <stddef.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/face/face_collect_system.h"
#include "systems/front/system/front_table.h"

static const char SYSTEM_PAGE[] = "system";

static void system_put_page(clubd_plan_desk *plan, core_str_t name, core_buf_t *title) {
    char room[PAGESERVE_NAME_BYTES + 1];
    core_buf_t text;
    const pageaddress_row *row;
    CORE_BUF_START(&text, room);
    core_buf_put_str(&text, name);
    row = core_buf_overflow(&text) ? NULL : clubd_plan_row_in(plan, core_buf_cstr(&text));
    if (row != NULL && row->title != NULL) core_buf_put_str(title, core_str_from_cstr(row->title));
}

static void system_put_action(core_str_t action, core_buf_t *title) {
    core_str_t word = {0};
    core_str_t rest = action;
    while (core_str_split_once(rest, core_str_from_cstr("_"), &word, &rest)) {
        core_buf_put_str(title, word);
        core_buf_put_char(title, ' ');
    }
    core_buf_put_str(title, word);
}

static void system_title(void *context, uint8_t kind, core_str_t name, core_buf_t *title) {
    core_str_t family = {0};
    core_str_t action = {0};
    if (kind == TIMEROW_PAGE) system_put_page(context, name, title);
    if (kind == TIMEROW_PAGE || !core_str_split_once(name, core_str_from_cstr("."), &family, &action)) return;
    for (size_t index = 0; index < FRONT_FAMILIES; index++) {
        if (!core_str_eq(family, core_str_from_cstr(front_families[index].name))) continue;
        core_buf_put_str(title, core_str_from_cstr(front_families[index].title));
        core_buf_put_str(title, core_str_from_cstr(", "));
        system_put_action(action, title);
        return;
    }
}

static clubd_figures_ask system_ask(const root_page_ports *ports, const root_page_times *times, int64_t now_utc) {
    return (clubd_figures_ask){.sums = times->sums,
                               .alarms = clubd_page_state(ports, "notify.watch", sizeof(watchbook_state)),
                               .outside = clubd_page_state(ports, "outside.status", sizeof(outside_status_status)),
                               .rooms = times->watch_room,
                               .title = system_title,
                               .own_page = core_str_from_cstr(SYSTEM_PAGE),
                               .now_utc = now_utc,
                               .sums_known = times->known,
                               .days_unread = times->days_unread};
}

void clubd_page_system_told(clubd_page_system *held, const root_page_ports *ports, face_day_ask *ask) {
    if (ports == NULL || !face_shows_system(ask)) return;
    const root_page_times times = ports->times(ports->context);
    ask->system = &held->figures.facts;
    if (held->taken_utc == ask->now_utc && held->requests == times.sums->requests) return;
    clubd_figures_ask figures = system_ask(ports, &times, ask->now_utc);
    figures.title_context = held->plan;
    clubd_figures_take(&held->figures, &figures);
    held->taken_utc = ask->now_utc;
    held->requests = times.sums->requests;
}
