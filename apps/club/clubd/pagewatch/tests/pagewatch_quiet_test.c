#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/pagewatch/clubd_pagewatch.h"
#include "apps/club/clubd/pagewatch/tests/time_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { QUIET_STEP_KINDS_MAX = 64, QUIET_EVENT_COUNT = 3, QUIET_HOUR_S = 3600 };

typedef struct quiet_event_kind {
    uint16_t system;
    uint16_t kind;
} quiet_event_kind;

static uint64_t quiet_prev_seq[CLUB_SYSTEMS];
static quiet_event_kind quiet_event_kinds[QUIET_STEP_KINDS_MAX];
static uint32_t quiet_event_kind_count;
static uint64_t quiet_last_sys_mark;
static uint32_t quiet_sys_mark_moves;
static uint32_t quiet_false_events_ok;
static uint32_t quiet_now_advanced;
static uint32_t quiet_non_sys_idle_changes;

static bool quiet_scan_event(void *context, const rawfile_record *record) {
    uint16_t system;
    (void)context;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    if (record->system == 0) return true;
    system = ev_system_place(record->system);
    if (system >= CLUB_SYSTEMS || record->head.seq < quiet_prev_seq[system]) return true;
    if (quiet_event_kind_count < QUIET_STEP_KINDS_MAX) {
        quiet_event_kinds[quiet_event_kind_count++] = (quiet_event_kind){system, record->head.kind};
    }
    return true;
}

static bool quiet_event_touches_page(uint16_t page_index) {
    for (uint32_t idx = 0; idx < quiet_event_kind_count; idx++) {
        if (clubd_pagewatch_kind_touches_page(&time_kit.watch, quiet_event_kinds[idx].system, quiet_event_kinds[idx].kind, page_index)) {
            return true;
        }
    }
    return false;
}

static bool quiet_fire_event(uint32_t slot) {
    if (slot == 0) return keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":777");
    if (slot == 1) return keys_kit_call("caller01", "recipes", "\"action\":\"set\",\"product\":\"101\",\"components\":[{\"stock\":\"501\",\"amount\":55}]");
    return keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Timed Note\",\"body\":\"Wipe.\"");
}

static bool quiet_check_event(uint64_t since, uint32_t slot) {
    clubd_pagewatch_world world = time_kit_world();
    for (uint16_t system = 0; system < CLUB_SYSTEMS; system++) quiet_prev_seq[system] = evhost_next_seq(&clubd_kit_sim.memory.host, system);
    if (!quiet_fire_event(slot)) return false;
    quiet_event_kind_count = 0;
    if (evhost_scan(&clubd_kit_sim.memory.host, quiet_scan_event, NULL) != EVHOST_OK || quiet_event_kind_count == 0) return false;
    if (!clubd_pagewatch_sync(&time_kit.watch, &world)) return false;
    for (size_t page = 0; page < TIME_KIT_PAGES; page++) {
        const char *address = time_kit_address_of(&time_kit_pages[page]);
        uint16_t page_index = 0;
        clubd_pagewatch_ask ask = {.ports = &clubd_kit_sim.memory.pages.ports,
                                   .address = core_str_from_cstr(address), .since = since,
                                   .now_utc = time_kit.now, .person = TIME_KIT_OWNER, .by_minute = false};
        clubd_pagewatch_verdict want;
        clubd_pagewatch_verdict got;
        if (!clubd_pagewatch_page_index(&time_kit.watch, core_str_from_cstr(address), &page_index)) return false;
        want = quiet_event_touches_page(page_index) ? CLUBD_PAGEWATCH_CHANGED : CLUBD_PAGEWATCH_SAME;
        got = clubd_pagewatch_state(&time_kit.watch, &ask);
        if (got != want) {
            (void)snprintf(time_kit.first_fail, sizeof time_kit.first_fail, "ev%u %s got=%s want=%s", slot, address,
                           clubd_pagewatch_verdict_name(got), clubd_pagewatch_verdict_name(want));
            time_kit.failed = true;
            return false;
        }
    }
    quiet_false_events_ok += 1u;
    return true;
}

static bool quiet_check_idle_step(uint64_t since, int32_t club_day_at_since) {
    int32_t club_day_now = words_shown_day(time_kit.now, VENUE_CALENDAR_UTC_OFFSET_S);
    bool crossed_day = club_day_now != club_day_at_since;
    bool sys_moved = time_kit.watch.system_mark_version > since;
    if (time_kit.watch.last_system_mark != quiet_last_sys_mark) {
        fprintf(stderr, "pagewatch false: system_mark changed at now=%lld (utc_hour=%lld) old=%llu new=%llu\n",
                (long long)time_kit.now, (long long)(time_kit.now / QUIET_HOUR_S),
                (unsigned long long)quiet_last_sys_mark, (unsigned long long)time_kit.watch.last_system_mark);
        quiet_last_sys_mark = time_kit.watch.last_system_mark;
        quiet_sys_mark_moves += 1u;
    }
    for (size_t page = 0; page < TIME_KIT_PAGES; page++) {
        const char *address = time_kit_address_of(&time_kit_pages[page]);
        clubd_pagewatch_ask ask = {.ports = &clubd_kit_sim.memory.pages.ports,
                                   .address = core_str_from_cstr(address), .since = since,
                                   .now_utc = time_kit.now, .person = TIME_KIT_OWNER, .by_minute = false};
        clubd_pagewatch_verdict got = clubd_pagewatch_state(&time_kit.watch, &ask);
        clubd_pagewatch_verdict want = crossed_day ? CLUBD_PAGEWATCH_CHANGED : CLUBD_PAGEWATCH_SAME;
        bool is_sys = strcmp(time_kit_pages[page].name, "system") == 0;
        if (got != want && (!is_sys || !sys_moved)) {
            if (!is_sys) quiet_non_sys_idle_changes += 1u;
            (void)snprintf(time_kit.first_fail, sizeof time_kit.first_fail, "idle %s at %lld got=%s want=%s",
                           address, (long long)time_kit.now, clubd_pagewatch_verdict_name(got), clubd_pagewatch_verdict_name(want));
            time_kit.failed = true;
            return false;
        }
    }
    return true;
}

typedef struct quiet_false_walk {
    uint64_t since;
    int32_t club_day;
    uint32_t steps;
    uint32_t day_changes;
    uint32_t next_event;
} quiet_false_walk;

static bool quiet_false_step(ctest_t *test, quiet_false_walk *walk) {
    clubd_pagewatch_world world;
    int32_t day_now;
    time_kit.now = time_kit_next_step(time_kit.now);
    world = time_kit_world();
    CHECK(test, clubd_pagewatch_sync(&time_kit.watch, &world));
    if (clubd_pagewatch_now(&time_kit.watch) > walk->since) quiet_now_advanced += 1u;
    walk->steps += 1u;
    if (!quiet_check_idle_step(walk->since, walk->club_day)) return false;
    if (time_kit.watch.system_mark_version > walk->since) walk->since = clubd_pagewatch_now(&time_kit.watch);
    day_now = words_shown_day(time_kit.now, VENUE_CALENDAR_UTC_OFFSET_S);
    if (day_now != walk->club_day) {
        walk->day_changes += 1u;
        walk->since = clubd_pagewatch_now(&time_kit.watch);
        walk->club_day = day_now;
        return true;
    }
    if (walk->next_event < QUIET_EVENT_COUNT && walk->steps == 10u + walk->next_event * 30u) {
        if (!quiet_check_event(walk->since, walk->next_event)) return false;
        walk->next_event += 1u;
        walk->since = clubd_pagewatch_now(&time_kit.watch);
    }
    return true;
}

static void t_twenty_six_hours_by_minute_false(ctest_t *test) {
    quiet_false_walk walk = {0};
    quiet_sys_mark_moves = 0;
    quiet_false_events_ok = 0;
    quiet_now_advanced = 0;
    quiet_non_sys_idle_changes = 0;
    CHECK(test, time_kit_setup());
    walk.since = clubd_pagewatch_now(&time_kit.watch);
    quiet_last_sys_mark = time_kit.watch.last_system_mark;
    walk.club_day = words_shown_day(time_kit.now, VENUE_CALENDAR_UTC_OFFSET_S);
    while (time_kit.now < time_kit.start + TIME_KIT_SPAN_S) {
        if (!quiet_false_step(test, &walk)) break;
    }
    fprintf(stderr, "pagewatch time false: steps=%u now_advanced=%u day_changes=%u events_ok=%u sys_mark_moves=%u non_sys_idle=%u\n",
            walk.steps, quiet_now_advanced, walk.day_changes, quiet_false_events_ok, quiet_sys_mark_moves, quiet_non_sys_idle_changes);
    CHECK_EQ_STR(test, time_kit.first_fail, "");
    CHECK(test, !time_kit.failed && quiet_now_advanced > 0 && walk.day_changes == 1u && quiet_false_events_ok == QUIET_EVENT_COUNT);
    CHECK_EQ_U64(test, quiet_non_sys_idle_changes, 0);
}

CTEST_SUITE("clubd_pagewatch_quiet",
            {"twenty_six_hours_by_minute_false", t_twenty_six_hours_by_minute_false})
