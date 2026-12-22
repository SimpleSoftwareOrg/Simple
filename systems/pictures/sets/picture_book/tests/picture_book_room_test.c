#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/sets/picture_book/tests/picture_book_bench.h"

static bool room_for(uint32_t night, int64_t day) {
    uint8_t subject[16];
    picture_book_bench_night(night, subject);
    return picture_book_has_room(picture_book_bench_book(), 1, subject, day * 86400 * 1000000);
}

static void room_fill(uint32_t count, int64_t first_end_day) {
    for (uint32_t night = 1; night <= count; night++) {
        picture_book_bench_event(night, first_end_day + night);
        picture_book_bench_bring(night, 3, night);
    }
}

static void t_the_193rd_upcoming_set_is_refused_and_counted(ctest_t *test) {
    picture_book_bench_open();
    room_fill(192, 100);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.sets_refused, 0);
    CHECK(test, !room_for(193, 100) && room_for(192, 100));
    picture_book_bench_bring(193, 3, 193);
    CHECK(test, picture_book_bench_set(193) == NULL && picture_book_bench_set(1) != NULL);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.sets_refused, 1);
}

static void t_the_over_set_with_the_earliest_end_leaves(ctest_t *test) {
    picture_book_bench_open();
    room_fill(192, 100);
    picture_book_bench_event(7, 101);
    picture_book_bench_event(9, 100);
    picture_book_bench_event(1, 102);
    picture_book_bench_day(102);
    CHECK(test, room_for(193, 102));
    picture_book_bench_bring(193, 3, 193);
    CHECK(test, picture_book_bench_set(9) == NULL && picture_book_bench_set(7) != NULL);
    picture_book_bench_bring(194, 3, 194);
    CHECK(test, picture_book_bench_set(7) == NULL && picture_book_bench_set(1) != NULL);
    picture_book_bench_bring(195, 3, 195);
    picture_book_bench_bring(196, 3, 196);
    CHECK(test, picture_book_bench_set(1) == NULL);
}

static void t_a_set_is_over_exactly_at_its_end(ctest_t *test) {
    picture_book_bench_open();
    room_fill(192, 200);
    picture_book_bench_event(1, 150);
    picture_book_bench_time(INT64_C(150) * 86400 * 1000000 - 1);
    picture_book_bench_bring(193, 3, 193);
    CHECK(test, picture_book_bench_set(193) == NULL);
    picture_book_bench_day(150);
    picture_book_bench_bring(193, 3, 193);
    CHECK(test, picture_book_bench_set(193) != NULL && picture_book_bench_set(1) == NULL);
}

static void t_a_night_the_calendar_never_told_counts_as_upcoming(ctest_t *test) {
    picture_book_bench_open();
    for (uint32_t night = 1; night <= 192; night++) picture_book_bench_bring(night, 3, night);
    picture_book_bench_day(40000);
    picture_book_bench_bring(193, 3, 193);
    CHECK(test, picture_book_bench_set(193) == NULL);
    picture_book_bench_event(5, 200);
    picture_book_bench_bring(193, 3, 193);
    CHECK(test, picture_book_bench_set(193) != NULL && picture_book_bench_set(5) == NULL);
}

static void t_a_moved_night_takes_its_newest_end(ctest_t *test) {
    picture_book_bench_open();
    room_fill(192, 300);
    picture_book_bench_day(110);
    picture_book_bench_event(4, 500);
    picture_book_bench_day(105);
    picture_book_bench_event(4, 106);
    CHECK_EQ_I64(test, picture_book_bench_set(4)->end_s, INT64_C(500) * 86400);
    picture_book_bench_day(110);
    picture_book_bench_event(4, 107);
    CHECK_EQ_I64(test, picture_book_bench_set(4)->end_s, INT64_C(107) * 86400);
}

static void room_check_span(ctest_t *test, uint8_t kind, int64_t end_day) {
    sets_span span = {.first_day = 20819, .brand = 1};
    sets_attached event = picture_book_bench_own(1, 3, 500);
    event.subject_kind = kind;
    CHECK(test, sets_subject_build(kind, &span, event.subject));
    picture_book_bench_open();
    picture_book_bench_attached(&event);
    for (uint32_t night = 2; night <= 192; night++) picture_book_bench_bring(night, 3, night);
    CHECK(test, !room_for(193, end_day));
    CHECK(test, room_for(193, end_day + 1));
}

static void t_a_week_ends_after_7_days_and_a_month_with_the_next(ctest_t *test) {
    room_check_span(test, 2, 20819 + 7);
    room_check_span(test, 3, 20819 + 31);
}

static void t_a_65th_note_takes_the_place_of_an_over_one_only(ctest_t *test) {
    picture_book_bench_open();
    for (uint32_t night = 1; night <= 65; night++) picture_book_bench_event(night, 200 + night);
    for (uint32_t night = 1; night <= 64; night++) picture_book_bench_note(night, "darker");
    picture_book_bench_note(65, "darker");
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.notes_refused, 1);
    CHECK(test, picture_book_bench_set(65) == NULL);
    picture_book_bench_note(64, "lighter");
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.notes_refused, 1);
    picture_book_bench_day(202);
    picture_book_bench_note(65, "darker");
    CHECK(test, picture_book_bench_set(65) != NULL && picture_book_bench_set(65)->note != 0);
    CHECK(test, picture_book_bench_set(1) == NULL && picture_book_bench_set(2) != NULL);
}

static void t_a_set_that_leaves_frees_its_note(ctest_t *test) {
    picture_book_bench_open();
    room_fill(192, 200);
    picture_book_bench_note(1, "darker");
    picture_book_bench_day(202);
    picture_book_bench_bring(193, 3, 193);
    CHECK(test, picture_book_bench_set(1) == NULL);
    CHECK_EQ_U64(test, picture_book_bench_book()->notes[0].held, 0);
    CHECK_EQ_U64(test, picture_book_bench_set(193)->note, 0);
}

static void t_the_ends_keep_512_upcoming_events(ctest_t *test) {
    picture_book_bench_open();
    for (uint32_t night = 1; night <= 512; night++) picture_book_bench_event(night, 200 + night);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.ends_refused, 0);
    picture_book_bench_event(600, 50);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.ends_refused, 0);
    picture_book_bench_event(513, 900);
    CHECK_EQ_U64(test, picture_book_bench_book()->counts.ends_refused, 1);
    picture_book_bench_day(203);
    picture_book_bench_event(514, 201);
    picture_book_bench_bring(1, 3, 1);
    CHECK_EQ_U64(test, picture_book_bench_set(1)->end_known, 1);
    picture_book_bench_event(513, 900);
    picture_book_bench_bring(513, 3, 1);
    CHECK_EQ_I64(test, picture_book_bench_set(513)->end_s, INT64_C(900) * 86400);
    picture_book_bench_bring(600, 3, 1);
    CHECK_EQ_U64(test, picture_book_bench_set(600)->end_known, 0);
}

static void t_the_outermost_times_are_survived(ctest_t *test) {
    calendar_event_set event = {.start_utc = INT64_MIN, .end_utc = INT64_MAX, .brand = 1};
    picture_book_bench_open();
    picture_book_bench_night(1, event.event_id);
    picture_book_bench_time(INT64_MIN);
    CHECK(test, picture_book_bench_fold(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event));
    picture_book_bench_bring(1, 3, 1);
    picture_book_bench_time(INT64_MAX);
    picture_book_bench_bring(1, 3, 2);
    event.end_utc = INT64_MIN;
    CHECK(test, picture_book_bench_fold(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event));
    CHECK_EQ_I64(test, picture_book_bench_set(1)->end_s, INT64_MIN);
    uint8_t hash[32];
    picture_book_bench_hash(1, hash);
    CHECK(test, picture_book_wants(picture_book_bench_book(), hash, INT64_MAX));
}

CTEST_SUITE("picture_book_room",
            {"the_193rd_upcoming_set_is_refused_and_counted", t_the_193rd_upcoming_set_is_refused_and_counted},
            {"the_over_set_with_the_earliest_end_leaves", t_the_over_set_with_the_earliest_end_leaves},
            {"a_set_is_over_exactly_at_its_end", t_a_set_is_over_exactly_at_its_end},
            {"a_night_the_calendar_never_told_counts_as_upcoming", t_a_night_the_calendar_never_told_counts_as_upcoming},
            {"a_moved_night_takes_its_newest_end", t_a_moved_night_takes_its_newest_end},
            {"a_week_ends_after_7_days_and_a_month_with_the_next", t_a_week_ends_after_7_days_and_a_month_with_the_next},
            {"a_65th_note_takes_the_place_of_an_over_one_only", t_a_65th_note_takes_the_place_of_an_over_one_only},
            {"a_set_that_leaves_frees_its_note", t_a_set_that_leaves_frees_its_note},
            {"the_ends_keep_512_upcoming_events", t_the_ends_keep_512_upcoming_events},
            {"the_outermost_times_are_survived", t_the_outermost_times_are_survived})
