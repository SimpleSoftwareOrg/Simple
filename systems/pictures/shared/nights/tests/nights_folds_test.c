#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/pictures/shared/nights/tests/nights_bench.h"

static char long_text[1100];

static void folds_text(void) {
    memset(long_text, 'a', sizeof long_text);
}

static void folds_full(uint32_t night) {
    static const char *const variants[] = {"portrait", "nothing", "landscape-text", ""};
    nights_bench_event(night, 200);
    nights_bench_name(night, "Night One");
    nights_bench_lineup(night, "Ada, Bo", 7);
    nights_bench_series(night, 9);
    nights_bench_images(night, variants, "https://x.test/a.jpg", 4);
}

static void t_the_times_and_brands_of_a_night_are_kept(ctest_t *test) {
    nights_bench_open();
    folds_full(1);
    const nights_night *night = nights_bench_night(1);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK(test, night->end_s == 200 * 86400 && night->start_s == 200 * 86400 - 21600);
    CHECK(test, night->brand == 1 && night->extra_brands == 2 && night->status == 3);
}

static void t_the_name_line_up_and_series_of_a_night_are_kept(ctest_t *test) {
    nights_bench_open();
    folds_full(1);
    const nights_night *night = nights_bench_night(1);
    CHECK(test, night != NULL);
    if (night == NULL) return;
    CHECK(test, night->name_bytes == 9 && memcmp(night->name, "Night One", 9) == 0);
    CHECK(test, night->djs_bytes == 7 && memcmp(night->djs, "Ada, Bo", 7) == 0);
    CHECK_EQ_U64(test, night->series_id[0], 9);
}

static void t_website_pictures_are_kept_by_size_and_address_hash(ctest_t *test) {
    uint8_t expected[NIGHTS_HASH_BYTES];
    nights_bench_open();
    folds_full(1);
    const nights_night *night = nights_bench_night(1);
    CHECK(test, sha256_of("https://x.test/a.jpg", 20, expected));
    CHECK(test, night != NULL && night->image_count == 2);
    CHECK(test, night != NULL && night->images[0].size == SETS_SIZE_PORTRAIT && night->images[1].size == SETS_SIZE_LANDSCAPE);
    CHECK(test, night != NULL && memcmp(night->images[0].hash, expected, sizeof expected) == 0);
}

static void t_sixteen_pictures_are_kept_and_seventeen_change_nothing(ctest_t *test) {
    const char *variants[17];
    for (uint32_t index = 0; index < 17; index++) variants[index] = "square";
    nights_bench_open();
    nights_bench_event(1, 200);
    nights_bench_images(1, variants, "https://x.test/a.jpg", 16);
    CHECK(test, nights_bench_night(1) != NULL && nights_bench_night(1)->image_count == 16);
    nights_bench_images(1, variants, "https://x.test/b.jpg", 17);
    CHECK(test, nights_bench_night(1) != NULL && nights_bench_night(1)->image_count == 16);
    CHECK_EQ_U64(test, nights_bench_book()->unapplied, 1);
}

static void t_parts_before_the_event_are_kept_for_it(ctest_t *test) {
    nights_bench_open();
    nights_bench_name(1, "Early");
    nights_bench_lineup(1, "Cy", 2);
    nights_bench_series(1, 4);
    CHECK(test, nights_bench_night(1) == NULL);
    nights_bench_event(1, 200);
    const nights_night *night = nights_bench_night(1);
    CHECK(test, night != NULL && night->name_bytes == 5 && night->djs_bytes == 2 && night->series_id[0] == 4);
}

static void t_a_removed_event_frees_its_place_and_a_later_set_brings_it_back(ctest_t *test) {
    nights_bench_open();
    nights_bench_event(1, 200);
    nights_bench_remove(1);
    CHECK(test, nights_bench_night(1) == NULL && nights_bench_book()->nights[0].parts == 0);
    nights_bench_event(1, 200);
    CHECK(test, nights_bench_night(1) != NULL && nights_bench_book()->came_back == 0);
}

static void t_a_line_up_of_1024_bytes_is_kept_and_1025_is_left_empty(ctest_t *test) {
    folds_text();
    nights_bench_open();
    nights_bench_event(1, 200);
    nights_bench_lineup(1, long_text, 1024);
    CHECK(test, nights_bench_night(1) != NULL && nights_bench_night(1)->djs_bytes == 1024);
    CHECK_EQ_U64(test, nights_bench_book()->unapplied, 0);
    nights_bench_lineup(1, long_text, 1025);
    CHECK(test, nights_bench_night(1) != NULL && nights_bench_night(1)->djs_bytes == 0);
    CHECK_EQ_U64(test, nights_bench_book()->unapplied, 1);
}

static void t_a_name_of_56_bytes_is_kept_and_57_is_left_empty_and_counted(ctest_t *test) {
    folds_text();
    nights_bench_open();
    nights_bench_event(1, 200);
    nights_bench_name_bytes(1, long_text, 56);
    CHECK(test, nights_bench_night(1) != NULL && nights_bench_night(1)->name_bytes == 56);
    nights_bench_name_bytes(1, long_text, 57);
    CHECK(test, nights_bench_night(1) != NULL && nights_bench_night(1)->name_bytes == 0);
    CHECK_EQ_U64(test, nights_bench_book()->unapplied, 1);
}

static void folds_bad_event(void) {
    calendar_event_set event = {.start_utc = 5, .end_utc = 5};
    nights_bench_id(1, event.event_id);
    (void)nights_bench_fold(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    event.end_utc = 9;
    event.reserved[0] = 1;
    (void)nights_bench_fold(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
    event.reserved[0] = 0;
    memset(event.event_id, 0, sizeof event.event_id);
    (void)nights_bench_fold(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event);
}

static void t_bad_entries_change_nothing_but_the_count(ctest_t *test) {
    static nights_state kept;
    calendar_put_name name = {.text_bytes = 4};
    calendar_drop_event drop = {{0}};
    nights_bench_open();
    nights_bench_event(2, 200);
    memcpy(&kept, nights_bench_state(), sizeof kept);
    folds_bad_event();
    nights_bench_id(1, name.event_id);
    (void)nights_bench_fold(PICTURES_FOREIGN_CALENDAR_EVENT_NAMED, &name, sizeof name);
    (void)nights_bench_fold(PICTURES_FOREIGN_CALENDAR_EVENT_REMOVED, &drop, sizeof drop);
    CHECK_EQ_U64(test, nights_bench_book()->unapplied, 5);
    kept.book.unapplied = 5;
    CHECK(test, memcmp(&kept, nights_bench_state(), sizeof kept) == 0);
}

static void t_an_unsynced_tick_is_ignored(ctest_t *test) {
    clock_tick tick = {.at_s = 0};
    nights_bench_open();
    nights_bench_time(INT64_MIN);
    CHECK(test, nights_bench_fold(SETS_CLOCK_TICK, &tick, sizeof tick));
    CHECK(test, nights_bench_book()->tick_us == 0 && nights_bench_book()->newest_us == 0);
    nights_bench_tick(150);
    CHECK_EQ_I64(test, nights_bench_book()->tick_us, 150LL * 86400 * 1000000);
}

CTEST_SUITE("nights_folds",
            {"the_times_and_brands_of_a_night_are_kept", t_the_times_and_brands_of_a_night_are_kept},
            {"the_name_line_up_and_series_of_a_night_are_kept", t_the_name_line_up_and_series_of_a_night_are_kept},
            {"website_pictures_are_kept_by_size_and_address_hash", t_website_pictures_are_kept_by_size_and_address_hash},
            {"sixteen_pictures_are_kept_and_seventeen_change_nothing", t_sixteen_pictures_are_kept_and_seventeen_change_nothing},
            {"parts_before_the_event_are_kept_for_it", t_parts_before_the_event_are_kept_for_it},
            {"a_removed_event_frees_its_place_and_a_later_set_brings_it_back", t_a_removed_event_frees_its_place_and_a_later_set_brings_it_back},
            {"a_line_up_of_1024_bytes_is_kept_and_1025_is_left_empty", t_a_line_up_of_1024_bytes_is_kept_and_1025_is_left_empty},
            {"a_name_of_56_bytes_is_kept_and_57_is_left_empty_and_counted", t_a_name_of_56_bytes_is_kept_and_57_is_left_empty_and_counted},
            {"bad_entries_change_nothing_but_the_count", t_bad_entries_change_nothing_but_the_count},
            {"an_unsynced_tick_is_ignored", t_an_unsynced_tick_is_ignored})
