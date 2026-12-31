#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/pagewatch/clubd_pagewatch.h"
#include "apps/club/clubd/pagewatch/tests/time_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"

static char time_before[TIME_KIT_PAGES][PAGE_KIT_REPLY_BYTES];
static char time_after[PAGE_KIT_REPLY_BYTES];
static uint32_t time_raw_diffs[TIME_KIT_PAGES];

static bool time_check_step(uint64_t since) {
    for (size_t page = 0; page < TIME_KIT_PAGES; page++) {
        const char *address = time_kit_address_of(&time_kit_pages[page]);
        clubd_pagewatch_ask ask = {.ports = &clubd_kit_sim.memory.pages.ports,
                                   .address = core_str_from_cstr(address), .since = since,
                                   .now_utc = time_kit.now, .person = TIME_KIT_OWNER, .by_minute = true};
        clubd_pagewatch_verdict verdict;
        bool differs;
        if (!time_kit_draw(address, time_after)) return false;
        differs = strcmp(time_before[page], time_after) != 0;
        verdict = clubd_pagewatch_state(&time_kit.watch, &ask);
        if (differs) time_raw_diffs[page] += 1u;
        if (differs && verdict != CLUBD_PAGEWATCH_CHANGED) {
            time_kit.failed = true;
            (void)snprintf(time_kit.first_fail, sizeof time_kit.first_fail, "%s at %lld got=%s",
                           address, (long long)time_kit.now, clubd_pagewatch_verdict_name(verdict));
            return false;
        }
        memcpy(time_before[page], time_after, sizeof time_after);
    }
    return true;
}

static void time_draw_initial(ctest_t *test) {
    for (size_t page = 0; page < TIME_KIT_PAGES; page++) {
        CHECK(test, time_kit_draw(time_kit_address_of(&time_kit_pages[page]), time_before[page]));
    }
}

static void time_check_all_diffed(ctest_t *test) {
    for (size_t page = 0; page < TIME_KIT_PAGES; page++) CHECK(test, time_raw_diffs[page] > 0);
}

static void time_check_hours(ctest_t *test, int64_t from, int64_t until) {
    memset(time_raw_diffs, 0, sizeof time_raw_diffs);
    CHECK(test, time_kit_setup());
    time_kit.now = time_kit.start + from;
    time_draw_initial(test);
    while (time_kit.now < time_kit.start + until) {
        clubd_pagewatch_world world = time_kit_world();
        CHECK(test, clubd_pagewatch_sync(&time_kit.watch, &world));
        time_kit.now = time_kit_next_step(time_kit.now);
        if (!time_check_step(clubd_pagewatch_now(&time_kit.watch))) break;
    }
    CHECK_EQ_STR(test, time_kit.first_fail, "");
    CHECK(test, !time_kit.failed && time_kit.now >= time_kit.start + until);
    time_check_all_diffed(test);
}

static void t_the_first_quarter_never_says_same_after_change(ctest_t *test) {
    time_check_hours(test, 0, TIME_KIT_SPAN_S / 4);
}

static void t_the_second_quarter_never_says_same_after_change(ctest_t *test) {
    time_check_hours(test, TIME_KIT_SPAN_S / 4, TIME_KIT_SPAN_S / 2);
}

static void t_the_third_quarter_never_says_same_after_change(ctest_t *test) {
    time_check_hours(test, TIME_KIT_SPAN_S / 2, TIME_KIT_SPAN_S / 4 * 3);
}

static void t_the_last_quarter_never_says_same_after_change(ctest_t *test) {
    time_check_hours(test, TIME_KIT_SPAN_S / 4 * 3, TIME_KIT_SPAN_S);
}

CTEST_SUITE("clubd_pagewatch_time",
            {"the_first_quarter_never_says_same_after_change", t_the_first_quarter_never_says_same_after_change},
            {"the_second_quarter_never_says_same_after_change", t_the_second_quarter_never_says_same_after_change},
            {"the_third_quarter_never_says_same_after_change", t_the_third_quarter_never_says_same_after_change},
            {"the_last_quarter_never_says_same_after_change", t_the_last_quarter_never_says_same_after_change})
