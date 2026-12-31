#include "apps/club/clubd/live/clubd_page_live.h"

#include <string.h>

#include "apps/club/clubd/page_keys/clubd_page_keys.h"

enum { LIVE_SECONDS_IN_MINUTE = 60 };

void clubd_page_live_told(clubd_page_live *live) {
    memset(&live->watch, 0, sizeof live->watch);
    memset(&live->follower, 0, sizeof live->follower);
    live->now_utc = 0;
    live->failed_minute = 0;
    live->begun = false;
    live->failed = false;
}

static bool live_clock(const root_page_ports *ports, int64_t *now_utc) {
    ports_wall_time_t now = {0};
    if (ports->wall.ops == NULL || ports->wall.ops->now_utc(ports->wall.ctx, &now) != PORTS_WALL_OK || now.sec < 1) return false;
    *now_utc = now.sec;
    return true;
}

static void live_follow_from_the_end(clubd_page_live *live, const root_page_log *log) {
    const evfollow_args args = {.files = log->files, .name = log->name, .buffer = live->buffer, .buffer_bytes = sizeof live->buffer, .after = log->end};
    if (evfollow_open(&live->follower, &args) != EVFOLLOW_OK) evfollow_close(&live->follower);
}

static bool live_rests(const clubd_page_live *live) {
    return live->failed && live->failed_minute == live->now_utc / LIVE_SECONDS_IN_MINUTE;
}

static bool live_catch_up(clubd_page_live *live, const clubd_page_live_from *from, const root_page_log *log) {
    const keycard_ask keys = clubd_page_keys_of(from->ports, from->links, from->link_count);
    const clubd_pagewatch_world world = {.follower = &live->follower, .plan = from->plan, .ports = from->ports, .keys = &keys,
                                         .now_utc = live->now_utc, .off_bits = from->off_bits, .press_bits = from->press_bits, .has_keys = true};
    if (!live->begun || live->failed) live_follow_from_the_end(live, log);
    const bool whole = live->begun ? clubd_pagewatch_sync(&live->watch, &world) : clubd_pagewatch_init(&live->watch, &world);
    live->begun = true;
    return whole || clubd_pagewatch_now(&live->watch) != 0;
}

static bool live_ready(clubd_page_live *live, const clubd_page_live_from *from) {
    if (from->ports == NULL || from->ports->log == NULL || !live_clock(from->ports, &live->now_utc)) return false;
    const root_page_log log = from->ports->log(from->ports->context);
    if (log.plan == NULL || live_rests(live)) return false;
    clubd_plan_looked_in(from->plan);
    live->failed = !live_catch_up(live, from, &log);
    live->failed_minute = live->now_utc / LIVE_SECONDS_IN_MINUTE;
    return !live->failed;
}

uint64_t clubd_page_live_mark(clubd_page_live *live, const clubd_page_live_from *from) {
    return live_ready(live, from) ? clubd_pagewatch_now(&live->watch) : 0;
}

pageline_state clubd_page_live_state(clubd_page_live *live, const clubd_page_live_from *from, const root_line_ask *ask) {
    if (!live_ready(live, from)) return PAGELINE_PAGE_CHANGED;
    const clubd_pagewatch_ask asked = {.ports = from->ports, .address = ask->address, .since = ask->since_mark, .now_utc = live->now_utc,
                                       .person = ask->person.number, .by_minute = false};
    switch (clubd_pagewatch_state(&live->watch, &asked)) {
        case CLUBD_PAGEWATCH_SAME:
            return PAGELINE_PAGE_SAME;
        case CLUBD_PAGEWATCH_GONE:
            return PAGELINE_PAGE_GONE;
        case CLUBD_PAGEWATCH_CHANGED:
        default:
            return PAGELINE_PAGE_CHANGED;
    }
}
