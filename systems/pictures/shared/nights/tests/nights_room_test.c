#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/shared/nights/tests/nights_bench.h"

static void room_fill(uint32_t count, int64_t first_day) {
    for (uint32_t night = 1; night <= count; night++) nights_bench_event(night, first_day + (int64_t)night);
}

static void t_128_nights_fit_and_a_129th_upcoming_one_is_refused_and_counted(ctest_t *test) {
    nights_bench_open();
    nights_bench_tick(100);
    room_fill(128, 200);
    CHECK_EQ_U64(test, nights_bench_book()->not_held, 0);
    nights_bench_event(129, 500);
    CHECK_EQ_U64(test, nights_bench_book()->not_held, 1);
    CHECK(test, nights_bench_night(129) == NULL && nights_bench_night(1) != NULL && nights_bench_night(128) != NULL);
}

static void t_the_over_night_with_the_earliest_end_gives_way(ctest_t *test) {
    nights_bench_open();
    nights_bench_tick(100);
    room_fill(128, 200);
    nights_bench_tick(204);
    nights_bench_event(129, 500);
    CHECK(test, nights_bench_night(1) == NULL && nights_bench_night(2) != NULL && nights_bench_night(129) != NULL);
    nights_bench_event(130, 501);
    CHECK(test, nights_bench_night(2) == NULL && nights_bench_night(3) != NULL);
    CHECK_EQ_U64(test, nights_bench_book()->not_held, 0);
}

static void t_a_past_night_older_than_every_over_one_is_not_kept(ctest_t *test) {
    nights_bench_open();
    nights_bench_tick(100);
    room_fill(128, 200);
    nights_bench_tick(400);
    nights_bench_event(129, 150);
    CHECK(test, nights_bench_night(129) == NULL && nights_bench_night(1) != NULL);
    CHECK_EQ_U64(test, nights_bench_book()->not_held, 0);
}

static void t_without_a_tick_the_latest_ends_stay(ctest_t *test) {
    nights_bench_open();
    room_fill(128, 200);
    nights_bench_event(129, 500);
    CHECK(test, nights_bench_night(1) == NULL && nights_bench_night(129) != NULL);
    nights_bench_event(130, 100);
    CHECK(test, nights_bench_night(130) == NULL && nights_bench_night(2) != NULL);
    CHECK_EQ_U64(test, nights_bench_book()->not_held, 1);
}

static void t_a_part_of_an_unknown_event_never_pushes_out_an_upcoming_night(ctest_t *test) {
    nights_bench_open();
    nights_bench_tick(100);
    room_fill(128, 200);
    nights_bench_name(500, "Early");
    CHECK_EQ_U64(test, nights_bench_book()->parts_dropped, 1);
    CHECK_EQ_U64(test, nights_bench_book()->not_held, 0);
    nights_bench_tick(202);
    nights_bench_name(500, "Early");
    nights_bench_event(500, 600);
    CHECK(test, nights_bench_night(500) != NULL && nights_bench_night(500)->name_bytes == 5 && nights_bench_night(1) == NULL);
}

static void t_a_record_without_its_event_gives_way_before_an_upcoming_night(ctest_t *test) {
    nights_bench_open();
    nights_bench_tick(100);
    nights_bench_name(500, "Bare");
    room_fill(127, 200);
    nights_bench_event(128, 900);
    CHECK(test, nights_bench_night(128) != NULL && nights_bench_book()->not_held == 0);
    nights_bench_event(500, 901);
    CHECK_EQ_U64(test, nights_bench_book()->not_held, 1);
}

static void t_the_sizes_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(nights_state), 518280);
    CHECK_EQ_U64(test, sizeof(nights_night), 3960);
    CHECK_EQ_U64(test, NIGHTS_COUNT, 128);
    CHECK_EQ_U64(test, NIGHTS_NAME, 56);
    CHECK_EQ_U64(test, NIGHTS_DJS, 1024);
    CHECK_EQ_U64(test, NIGHTS_IMAGES, 16);
    CHECK_EQ_U64(test, NIGHTS_OKS, 2);
    CHECK_EQ_U64(test, NIGHTS_LOST, 512);
    CHECK(test, sizeof(nights_state) + 663072 < 1200000);
}

CTEST_SUITE("nights_room",
            {"128_nights_fit_and_a_129th_upcoming_one_is_refused_and_counted", t_128_nights_fit_and_a_129th_upcoming_one_is_refused_and_counted},
            {"the_over_night_with_the_earliest_end_gives_way", t_the_over_night_with_the_earliest_end_gives_way},
            {"a_past_night_older_than_every_over_one_is_not_kept", t_a_past_night_older_than_every_over_one_is_not_kept},
            {"without_a_tick_the_latest_ends_stay", t_without_a_tick_the_latest_ends_stay},
            {"a_part_of_an_unknown_event_never_pushes_out_an_upcoming_night", t_a_part_of_an_unknown_event_never_pushes_out_an_upcoming_night},
            {"a_record_without_its_event_gives_way_before_an_upcoming_night", t_a_record_without_its_event_gives_way_before_an_upcoming_night},
            {"the_sizes_are_pinned", t_the_sizes_are_pinned})
