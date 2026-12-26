#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediabook/mediabook.h"

enum { NAME_ROOM = 32 };

static mbook_rates rates;

static mbook_email named(uint32_t number) {
    char text[NAME_ROOM];
    mbook_email email;
    (void)snprintf(text, sizeof text, "p%u@example.com", (unsigned)number);
    (void)mbook_email_set(&email, core_str_from_cstr(text));
    return email;
}

static void fresh(void) {
    memset(&rates, 0, sizeof rates);
}

static void note(uint32_t number, mbook_act act, uint32_t times, uint64_t now_ms) {
    mbook_email email = named(number);
    for (uint32_t count = 0; count < times; count++) mbook_note(&rates, &email, act, now_ms);
}

static bool allowed(uint32_t number, mbook_act act, uint64_t now_ms) {
    mbook_email email = named(number);
    return mbook_allowed(&rates, &email, act, now_ms);
}

typedef struct second_window {
    mbook_act counted;
    mbook_act asked;
    uint32_t most;
    uint32_t span_ms;
} second_window;

static void check_second_window(ctest_t *test, const second_window *window, uint64_t begin_ms) {
    uint64_t second_ms = begin_ms + window->span_ms;
    fresh();
    note(1, window->counted, window->most, begin_ms);
    CHECK(test, !allowed(1, window->asked, begin_ms));
    CHECK(test, allowed(1, window->asked, second_ms));
    note(1, window->counted, window->most - 1, second_ms);
    CHECK(test, allowed(1, window->asked, second_ms));
    note(1, window->counted, 1, second_ms + 10);
    CHECK(test, !allowed(1, window->asked, second_ms + 10));
    CHECK(test, !allowed(1, window->asked, second_ms + window->span_ms - 1));
    CHECK(test, allowed(1, window->asked, second_ms + window->span_ms));
}

static void t_sixty_reads_a_minute(ctest_t *test) {
    fresh();
    note(1, MBOOK_ACT_READ, MBOOK_READS_MINUTE - 1, 1000);
    CHECK(test, allowed(1, MBOOK_ACT_READ, 1000));
    note(1, MBOOK_ACT_READ, 1, 2000);
    CHECK(test, !allowed(1, MBOOK_ACT_READ, 1000 + MBOOK_MINUTE_MS - 1));
    CHECK(test, allowed(1, MBOOK_ACT_READ, 1000 + MBOOK_MINUTE_MS));
    CHECK(test, allowed(2, MBOOK_ACT_READ, 2000));
    CHECK(test, allowed(1, MBOOK_ACT_OPEN, 2000));
}

static void t_six_hundred_reads_an_hour(ctest_t *test) {
    uint64_t now_ms = 0;
    fresh();
    for (uint32_t minute = 0; minute < MBOOK_READS_HOUR / MBOOK_READS_MINUTE; minute++) {
        CHECK(test, allowed(1, MBOOK_ACT_READ, now_ms));
        note(1, MBOOK_ACT_READ, MBOOK_READS_MINUTE, now_ms);
        now_ms += MBOOK_MINUTE_MS;
    }
    CHECK(test, !allowed(1, MBOOK_ACT_READ, now_ms));
    CHECK(test, !allowed(1, MBOOK_ACT_READ, MBOOK_HOUR_MS - 1));
    CHECK(test, allowed(1, MBOOK_ACT_READ, MBOOK_HOUR_MS));
}

static void t_twenty_misses_stop_the_reads_for_ten_minutes(ctest_t *test) {
    fresh();
    note(1, MBOOK_ACT_MISS, MBOOK_MISSES - 1, 0);
    CHECK(test, allowed(1, MBOOK_ACT_READ, 0));
    note(1, MBOOK_ACT_MISS, 1, 10);
    CHECK(test, !allowed(1, MBOOK_ACT_READ, MBOOK_MISSES_MS - 1));
    CHECK(test, allowed(1, MBOOK_ACT_OPEN, 10));
    CHECK(test, allowed(1, MBOOK_ACT_READ, MBOOK_MISSES_MS));
}

static void t_sixty_uploads_an_hour(ctest_t *test) {
    fresh();
    note(1, MBOOK_ACT_OPEN, MBOOK_OPENS_HOUR - 1, 0);
    CHECK(test, allowed(1, MBOOK_ACT_OPEN, 0));
    note(1, MBOOK_ACT_OPEN, 1, 0);
    CHECK(test, !allowed(1, MBOOK_ACT_OPEN, MBOOK_HOUR_MS - 1));
    CHECK(test, allowed(1, MBOOK_ACT_READ, 0));
    CHECK(test, allowed(1, MBOOK_ACT_OPEN, MBOOK_HOUR_MS));
}

static void t_a_second_minute_of_reads_is_full_again(ctest_t *test) {
    static const second_window reads = {MBOOK_ACT_READ, MBOOK_ACT_READ, MBOOK_READS_MINUTE, MBOOK_MINUTE_MS};
    check_second_window(test, &reads, 1000);
}

static void t_a_second_ten_minutes_of_misses_are_full_again(ctest_t *test) {
    static const second_window misses = {MBOOK_ACT_MISS, MBOOK_ACT_READ, MBOOK_MISSES, MBOOK_MISSES_MS};
    check_second_window(test, &misses, 0);
}

static void t_a_second_hour_of_uploads_is_full_again(ctest_t *test) {
    static const second_window uploads = {MBOOK_ACT_OPEN, MBOOK_ACT_OPEN, MBOOK_OPENS_HOUR, MBOOK_HOUR_MS};
    check_second_window(test, &uploads, 5000);
}

static void t_a_full_table_refuses_a_new_person_until_one_is_idle(ctest_t *test) {
    fresh();
    for (uint32_t number = 0; number < MBOOK_PEOPLE; number++) note(number, MBOOK_ACT_READ, 1, number);
    CHECK(test, allowed(3, MBOOK_ACT_READ, 100));
    CHECK(test, !allowed(MBOOK_PEOPLE, MBOOK_ACT_READ, 100));
    note(MBOOK_PEOPLE, MBOOK_ACT_READ, 1, 100);
    CHECK(test, !allowed(MBOOK_PEOPLE, MBOOK_ACT_READ, MBOOK_HOUR_MS - 1));
    CHECK(test, allowed(MBOOK_PEOPLE, MBOOK_ACT_READ, MBOOK_HOUR_MS));
    note(MBOOK_PEOPLE, MBOOK_ACT_READ, MBOOK_READS_MINUTE, MBOOK_HOUR_MS);
    CHECK(test, !allowed(MBOOK_PEOPLE, MBOOK_ACT_READ, MBOOK_HOUR_MS));
    CHECK(test, allowed(1, MBOOK_ACT_READ, MBOOK_HOUR_MS));
}

static void t_nobody_is_never_allowed(ctest_t *test) {
    static const mbook_rates empty;
    mbook_email nobody = {.len = 0};
    fresh();
    mbook_note(&rates, &nobody, MBOOK_ACT_READ, 5);
    CHECK_EQ_MEM(test, &rates, sizeof rates, &empty, sizeof empty);
    CHECK(test, !mbook_allowed(&rates, &nobody, MBOOK_ACT_READ, 5));
    CHECK(test, !mbook_allowed(&rates, &nobody, MBOOK_ACT_OPEN, 5));
}

CTEST_SUITE("mbook_rates",
            {"sixty_reads_a_minute", t_sixty_reads_a_minute},
            {"six_hundred_reads_an_hour", t_six_hundred_reads_an_hour},
            {"twenty_misses_stop_the_reads_for_ten_minutes", t_twenty_misses_stop_the_reads_for_ten_minutes},
            {"sixty_uploads_an_hour", t_sixty_uploads_an_hour},
            {"a_second_minute_of_reads_is_full_again", t_a_second_minute_of_reads_is_full_again},
            {"a_second_ten_minutes_of_misses_are_full_again", t_a_second_ten_minutes_of_misses_are_full_again},
            {"a_second_hour_of_uploads_is_full_again", t_a_second_hour_of_uploads_is_full_again},
            {"a_full_table_refuses_a_new_person_until_one_is_idle", t_a_full_table_refuses_a_new_person_until_one_is_idle},
            {"nobody_is_never_allowed", t_nobody_is_never_allowed})
