#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"
#include "rt/require.h"

enum { HOUR_MS = 3600000, NOON_MS = 9 * HOUR_MS + 40 * 60000 };

static const char PHONE[] = "/look?at=/&wide=599&line=38";
static const char WIDE[] = "/look?at=/&wide=600&line=38";

static void pageserve_tally_looks(ctest_t *test, const char *page, uint32_t count) {
    static char saved_page[64];
    if (page != NULL) {
        size_t len = strlen(page);
        rigor_require(len < sizeof saved_page);
        memcpy(saved_page, page, len + 1u);
        pageserve_kit_asked.page = saved_page;
    } else {
        pageserve_kit_asked.page = NULL;
    }
    for (uint32_t index = 0; index < count; index++) CHECK_EQ_U64(test, pageserve_kit_told_target(PHONE), 200);
}

static void pageserve_tally_next_hour(ctest_t *test) {
    pageserve_kit_wait(HOUR_MS);
    pageserve_kit_lines_reset();
    CHECK_EQ_U64(test, pageserve_kit_told_target("/"), 200);
}

static void pageserve_an_hour_is_two_lines_at_the_next_request(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_tally_looks(test, "tonight", 3);
    pageserve_tally_looks(test, "night", 2);
    pageserve_tally_looks(test, "tonight", 1);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38&trouble=6,1"), 200);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38&trouble=1"), 200);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "");
    pageserve_tally_next_hour(test);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "I looks 10:00: tonight 6, night 2, trouble 1:2 6:1\n"
                                              "I slow 10:00: page tonight 0 us, read calendar.night 0 us, failed 0, limited 0\n");
    pageserve_kit_wait(HOUR_MS);
    pageserve_kit_lines_reset();
    CHECK_EQ_U64(test, pageserve_kit_told_target("/"), 200);
    CHECK(test, strstr(pageserve_kit_lines(), "looks") == NULL);
}

static void pageserve_the_line_waits_for_the_full_hour(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_tally_looks(test, "tonight", 1);
    pageserve_kit_wait(HOUR_MS - 1);
    pageserve_tally_looks(test, "tonight", 1);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "");
    pageserve_kit_wait(1);
    pageserve_tally_looks(test, "tonight", 1);
    CHECK(test, strstr(pageserve_kit_lines(), "looks 10:00: tonight 2\n") != NULL);
}

static void pageserve_the_slowest_page_and_read_are_named(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.steps_needed = 2;
    pageserve_kit_asked.step_ms = 4;
    pageserve_kit_asked.read = (pageserve_read){.name = core_str_from_cstr("calendar.night"), .micros = 1400};
    pageserve_tally_looks(test, "tonight", 1);
    pageserve_kit_asked.step_ms = 3;
    pageserve_kit_asked.read = (pageserve_read){.name = core_str_from_cstr("shifts.mine"), .micros = 1399};
    pageserve_tally_looks(test, "menu", 1);
    pageserve_kit_asked.ends = PAGESERVE_FAILED;
    CHECK_EQ_U64(test, pageserve_kit_told_target(PHONE), 503);
    pageserve_tally_next_hour(test);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "I looks 10:00: tonight 1, menu 2\n"
                                              "I slow 10:00: page tonight 8000 us, read calendar.night 1400 us, failed 1, limited 0\n");
}

static void pageserve_refused_and_unknown_count_as_other(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_U64(test, pageserve_kit_told_look("at=/&wide=412"), 400);
    pageserve_tally_looks(test, "tonight", PAGESERVE_LOOKS);
    CHECK_EQ_U64(test, pageserve_kit_told_target(PHONE), 429);
    pageserve_kit_asked.person.standing = PAGESERVE_NOBODY;
    CHECK_EQ_U64(test, pageserve_kit_told_target(PHONE), 200);
    pageserve_kit_asked.person.number = 77;
    pageserve_kit_asked.person.standing = PAGESERVE_LEFT;
    CHECK_EQ_U64(test, pageserve_kit_told_target(PHONE), 200);
    pageserve_tally_next_hour(test);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "I looks 10:00: tonight 120, other 4\n"
                                              "I slow 10:00: page tonight 0 us, read calendar.night 0 us, failed 0, limited 1\n");
}

static void pageserve_only_plain_page_names_are_told(ctest_t *test) {
    static const char *const names[] = {"", "Tonight", "night 26", "a@example.org", "abcdefghijklmnopqrstuvwxy", "other", "line\nbreak"};
    CHECK(test, pageserve_kit_start());
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) pageserve_tally_looks(test, names[index], 1);
    pageserve_tally_looks(test, "abcdefghijklmnopqrstuvwx", 1);
    pageserve_tally_next_hour(test);
    CHECK(test, strstr(pageserve_kit_lines(), "looks 10:00: abcdefghijklmnopqrstuvwx 1, other 7\n") != NULL);
}

static void pageserve_the_33rd_page_name_is_other(ctest_t *test) {
    char name[] = "page_a";
    CHECK(test, pageserve_kit_start());
    for (uint32_t index = 0; index < 33; index++) {
        name[5] = (char)(index < 26 ? 'a' + (char)index : '0' + (char)(index - 26));
        pageserve_kit_asked.person.number = 1 + index / 20;
        pageserve_tally_looks(test, name, 1);
    }
    pageserve_tally_next_hour(test);
    CHECK(test, strstr(pageserve_kit_lines(), ", page_5 1, other 1\n") != NULL);
}

static void pageserve_noon_tells_the_night_and_clears_it(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    pageserve_kit_wait(NOON_MS);
    pageserve_tally_looks(test, "tonight", 4);
    CHECK_EQ_U64(test, pageserve_kit_told_target(WIDE), 200);
    pageserve_kit_asked.person.number = 9;
    CHECK_EQ_U64(test, pageserve_kit_told_target(WIDE), 200);
    pageserve_kit_wait(16 * HOUR_MS);
    pageserve_tally_looks(test, "tonight", 1);
    pageserve_kit_lines_reset();
    pageserve_kit_wait(4 * HOUR_MS);
    pageserve_tally_looks(test, "tonight", 1);
    CHECK_EQ_STR(test, strstr(pageserve_kit_lines(), "I night"), "I night 2027-01-15: people 2, phone 5, wide 2, presses 0\n");
    pageserve_kit_lines_reset();
    pageserve_kit_wait((uint64_t)24 * HOUR_MS);
    pageserve_tally_looks(test, "tonight", 1);
    CHECK_EQ_STR(test, strstr(pageserve_kit_lines(), "I night"), "I night 2027-01-16: people 1, phone 1, wide 0, presses 0\n");
}

static void pageserve_only_known_people_count_in_the_night(ctest_t *test) {
    static const uint8_t standings[] = {PAGESERVE_NOBODY, PAGESERVE_LEFT, PAGESERVE_PAUSED, PAGESERVE_KNOWN};
    CHECK(test, pageserve_kit_start());
    for (uint32_t index = 0; index < sizeof standings; index++) {
        pageserve_kit_asked.person = (pageserve_person){.number = 70 + index, .standing = standings[index]};
        CHECK_EQ_U64(test, pageserve_kit_told_target(PHONE), 200);
        CHECK_EQ_U64(test, pageserve_kit_told_target(WIDE), 200);
    }
    pageserve_kit_lines_reset();
    pageserve_kit_wait((uint64_t)24 * HOUR_MS);
    pageserve_tally_looks(test, "tonight", 1);
    CHECK(test, strstr(pageserve_kit_lines(), ": people 1, phone 1, wide 1, presses 0\n") != NULL);
}

static void pageserve_the_129th_person_does_not_break_the_count(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    for (uint32_t number = 1; number <= 129; number++) {
        pageserve_kit_asked.person.number = number;
        pageserve_kit_wait(2000);
        pageserve_tally_looks(test, "tonight", 1);
    }
    pageserve_kit_lines_reset();
    pageserve_kit_wait((uint64_t)24 * HOUR_MS);
    pageserve_tally_looks(test, "tonight", 1);
    CHECK(test, strstr(pageserve_kit_lines(), ": people 128, phone 129, wide 0, presses 0\n") != NULL);
}

static void pageserve_ahead_is_in_no_count_or_slow_line(ctest_t *test) {
    static const char AHEAD[] = "/look?at=/&wide=412&line=38&trouble=1,2&ahead=1";
    CHECK(test, pageserve_kit_start());
    pageserve_kit_asked.page = "nights";
    pageserve_kit_asked.steps_needed = 2;
    pageserve_kit_asked.step_ms = 60;
    pageserve_kit_asked.read = (pageserve_read){.name = core_str_from_cstr("calendar.night"), .micros = 9000};
    CHECK_EQ_U64(test, pageserve_kit_told_target(AHEAD), 200);
    pageserve_kit_asked.ends = PAGESERVE_FAILED;
    CHECK_EQ_U64(test, pageserve_kit_told_target(AHEAD), 503);
    pageserve_kit_asked.ends = PAGESERVE_DONE;
    pageserve_kit_asked.refuses = true;
    CHECK_EQ_U64(test, pageserve_kit_told_target(AHEAD), 400);
    pageserve_kit_asked.refuses = false;
    CHECK_EQ_U64(test, pageserve_kit_driver.hour.page_count + pageserve_kit_driver.hour.others + pageserve_kit_driver.hour.failed, 0);
    CHECK_EQ_U64(test, pageserve_kit_driver.hour.limited + pageserve_kit_driver.hour.troubles[0] + pageserve_kit_driver.hour.troubles[1], 0);
    CHECK_EQ_U64(test, pageserve_kit_driver.hour.slow_page.len + pageserve_kit_driver.hour.slow_read.len, 0);
    CHECK_EQ_U64(test, pageserve_kit_driver.night.people_count + pageserve_kit_driver.night.phone + pageserve_kit_driver.night.wide, 0);
    CHECK_EQ_STR(test, pageserve_kit_lines(), "");
}

CTEST_SUITE("pageserve_tally", {"an_hour_is_two_lines_at_the_next_request", pageserve_an_hour_is_two_lines_at_the_next_request},
            {"ahead_is_in_no_count_or_slow_line", pageserve_ahead_is_in_no_count_or_slow_line},
            {"the_line_waits_for_the_full_hour", pageserve_the_line_waits_for_the_full_hour},
            {"the_slowest_page_and_read_are_named", pageserve_the_slowest_page_and_read_are_named},
            {"refused_and_unknown_count_as_other", pageserve_refused_and_unknown_count_as_other},
            {"only_plain_page_names_are_told", pageserve_only_plain_page_names_are_told},
            {"the_33rd_page_name_is_other", pageserve_the_33rd_page_name_is_other},
            {"noon_tells_the_night_and_clears_it", pageserve_noon_tells_the_night_and_clears_it},
            {"only_known_people_count_in_the_night", pageserve_only_known_people_count_in_the_night},
            {"the_129th_person_does_not_break_the_count", pageserve_the_129th_person_does_not_break_the_count})
