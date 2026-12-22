#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/sets/picture_book/tests/picture_book_bench.h"

enum { YEAR_NIGHTS = 312, YEAR_FIRST_DAY = 20819, YEAR_DAYS = 365, YEAR_AHEAD_DAYS = 40 };

static int64_t year_end_day(uint32_t night) {
    return YEAR_FIRST_DAY + (int64_t)(night - 1) * YEAR_DAYS / YEAR_NIGHTS + 1;
}

static void year_bring_span(uint8_t kind, uint32_t first_day, uint8_t brand) {
    sets_span span = {.first_day = first_day, .brand = brand};
    sets_attached event = picture_book_bench_own(1, 3, first_day);
    event.subject_kind = kind;
    if (sets_subject_build(kind, &span, event.subject)) picture_book_bench_attached(&event);
}

static uint32_t year_lost_upcoming(int64_t day) {
    uint32_t lost = 0;
    for (uint32_t night = 1; night <= YEAR_NIGHTS; night++) {
        int64_t end_day = year_end_day(night);
        if (end_day <= day || end_day > day + YEAR_AHEAD_DAYS) continue;
        lost += picture_book_bench_set(night) == NULL ? 1u : 0u;
    }
    return lost;
}

static uint32_t year_live(void) {
    uint32_t lost = 0;
    for (uint32_t offset = 0; offset < YEAR_DAYS; offset++) {
        int64_t day = YEAR_FIRST_DAY + (int64_t)offset;
        picture_book_bench_day(day);
        for (uint32_t night = 1; night <= YEAR_NIGHTS; night++) {
            int64_t brought = year_end_day(night) - YEAR_AHEAD_DAYS;
            if (brought == day || (offset == 0 && brought < day)) picture_book_bench_bring(night, 3, night);
        }
        for (uint8_t brand = 1; brand <= 2; brand++) {
            if (offset % 7 == 0) year_bring_span(SETS_SUBJECT_WEEK, YEAR_FIRST_DAY + offset, brand);
            if (offset % 30 == 0) year_bring_span(SETS_SUBJECT_MONTH, YEAR_FIRST_DAY + offset, brand);
        }
        lost += year_lost_upcoming(day);
    }
    return lost;
}

static void t_a_year_of_nights_weeks_and_months_never_loses_an_upcoming_set(ctest_t *test) {
    picture_book_bench_open();
    for (uint32_t night = 1; night <= YEAR_NIGHTS; night++) picture_book_bench_event(night, year_end_day(night));
    CHECK_EQ_U64(test, year_live(), 0);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.sets_refused, 0);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.ends_refused, 0);
    CHECK(test, picture_book_bench_set(1) == NULL);
}

static void t_a_night_a_year_ahead_finds_room_in_a_full_table(ctest_t *test) {
    picture_book_bench_open();
    picture_book_bench_day(YEAR_FIRST_DAY);
    for (uint32_t night = 1; night <= YEAR_NIGHTS; night++) picture_book_bench_event(night, year_end_day(night));
    picture_book_bench_event(1000, YEAR_FIRST_DAY + 365);
    for (uint32_t night = 1; night <= 192; night++) picture_book_bench_bring(night, 3, night);
    picture_book_bench_day(YEAR_FIRST_DAY + 1);
    picture_book_bench_bring(1000, 3, 1000);
    CHECK(test, picture_book_bench_set(1000) != NULL && picture_book_bench_set(1) == NULL && picture_book_bench_set(3) != NULL);
    CHECK_EQ_I64(test, picture_book_bench_set(1000)->end_s, (int64_t)(YEAR_FIRST_DAY + 365) * 86400);
    picture_book_bench_day(YEAR_FIRST_DAY + 300);
    for (uint32_t night = 193; night <= 312; night++) picture_book_bench_bring(night, 3, night);
    CHECK(test, picture_book_bench_set(1000) != NULL);
}

CTEST_SUITE("picture_book_year",
            {"a_year_of_nights_weeks_and_months_never_loses_an_upcoming_set", t_a_year_of_nights_weeks_and_months_never_loses_an_upcoming_set},
            {"a_night_a_year_ahead_finds_room_in_a_full_table", t_a_night_a_year_ahead_finds_room_in_a_full_table})
