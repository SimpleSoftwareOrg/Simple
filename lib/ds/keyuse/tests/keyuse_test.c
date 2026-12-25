#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/keyuse/keyuse.h"

enum { KEY = 7, VERSION = 3, PLACE = 2, SMALL = 4, USES = 1000, STEP_US = 3600000 };

static const int64_t START = 1000000000000000;
static const keyuse_report nothing;

static keyuse_row rows[KEYUSE_ROWS];
static keyuse_report given;

static void begin(void) {
    memset(rows, 0, sizeof rows);
}

static bool equals(keyuse_report wanted) {
    return given.last_us == wanted.last_us && given.times == wanted.times && given.version == wanted.version && given.key == wanted.key
        && given.place == wanted.place;
}

static keyuse_answer add(uint32_t capacity, keyuse_use use) {
    return keyuse_add(rows, capacity, &use, &given);
}

static void use_at(int64_t at_us) {
    add(SMALL, (keyuse_use){at_us, VERSION, KEY, PLACE});
}

static bool gives(int64_t now_us, keyuse_report wanted) {
    return keyuse_take(rows, SMALL, now_us, &given) && equals(wanted);
}

static bool gives_nothing(int64_t now_us) {
    return !keyuse_take(rows, SMALL, now_us, &given) && equals(nothing);
}

static void t_a_thousand_uses_in_an_hour_give_two_rows(ctest_t *test) {
    uint32_t told = 0;
    uint32_t times = 0;
    begin();
    for (uint32_t index = 0; index < USES; index++) {
        int64_t now = START + INT64_C(1) * index * STEP_US;
        use_at(now);
        while (told <= USES && keyuse_take(rows, SMALL, now, &given)) {
            told++;
            times += given.times;
        }
    }
    CHECK_EQ_U64(test, told, 1);
    CHECK_EQ_U64(test, times, 1);
    CHECK(test, gives_nothing(START + 3599999999));
    CHECK(test, gives(START + 3600000000, (keyuse_report){START + 3596400000, 999, VERSION, KEY, PLACE}));
    CHECK_EQ_U64(test, times + given.times, USES);
    CHECK(test, gives_nothing(START + 9 * KEYUSE_HOUR_US));
}

static void t_the_first_use_is_told_at_once(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, add(SMALL, (keyuse_use){START, VERSION, KEY, PLACE}), KEYUSE_ADDED);
    CHECK(test, equals(nothing));
    CHECK(test, gives(START, (keyuse_report){START, 1, VERSION, KEY, PLACE}));
    CHECK(test, gives_nothing(START));
}

static void t_an_unused_key_gives_no_row(ctest_t *test) {
    int64_t later = START + 100 * KEYUSE_HOUR_US;
    begin();
    CHECK(test, gives_nothing(START));
    use_at(START);
    CHECK(test, gives(START, (keyuse_report){START, 1, VERSION, KEY, PLACE}));
    CHECK(test, gives_nothing(START + KEYUSE_HOUR_US));
    CHECK(test, gives_nothing(later));
    use_at(later);
    CHECK(test, gives(later, (keyuse_report){later, 1, VERSION, KEY, PLACE}));
}

static void t_two_places_are_counted_apart(ctest_t *test) {
    begin();
    add(SMALL, (keyuse_use){START, VERSION, KEY, 2});
    add(SMALL, (keyuse_use){START + 1, VERSION, KEY, 5});
    add(SMALL, (keyuse_use){START + 2, VERSION, KEY, 2});
    add(SMALL, (keyuse_use){START + 3, VERSION, 8, 2});
    CHECK(test, gives(START + 3, (keyuse_report){START + 2, 2, VERSION, KEY, 2}));
    CHECK(test, gives(START + 3, (keyuse_report){START + 1, 1, VERSION, KEY, 5}));
    CHECK(test, gives(START + 3, (keyuse_report){START + 3, 1, VERSION, 8, 2}));
    CHECK(test, gives_nothing(START + 3));
}

static void t_a_new_version_begins_a_new_row(ctest_t *test) {
    begin();
    use_at(START);
    CHECK(test, gives(START, (keyuse_report){START, 1, VERSION, KEY, PLACE}));
    use_at(START + 1);
    add(SMALL, (keyuse_use){START + 2, VERSION + 1, KEY, PLACE});
    CHECK(test, gives(START + 2, (keyuse_report){START + 2, 1, VERSION + 1, KEY, PLACE}));
    CHECK(test, gives_nothing(START + 2));
    CHECK(test, gives(START + KEYUSE_HOUR_US, (keyuse_report){START + 1, 1, VERSION, KEY, PLACE}));
    CHECK(test, gives_nothing(START + KEYUSE_HOUR_US));
}

static bool gives_of_three(int64_t now_us, keyuse_report wanted) {
    return keyuse_take(rows, 3, now_us, &given) && equals(wanted);
}

static void t_a_full_table_tells_the_oldest_row_first(ctest_t *test) {
    begin();
    add(3, (keyuse_use){START + 5, 1, 1, 0});
    add(3, (keyuse_use){START + 1, 1, 2, 0});
    add(3, (keyuse_use){START + 1, 1, 3, 0});
    add(3, (keyuse_use){START + 2, 1, 2, 0});
    CHECK_EQ_U64(test, add(3, (keyuse_use){START + 9, 1, 4, 0}), KEYUSE_PUSHED);
    CHECK(test, equals((keyuse_report){START + 1, 1, 1, 3, 0}));
    CHECK(test, gives_of_three(START + 9, (keyuse_report){START + 5, 1, 1, 1, 0}));
    CHECK(test, gives_of_three(START + 9, (keyuse_report){START + 2, 2, 1, 2, 0}));
    CHECK(test, gives_of_three(START + 9, (keyuse_report){START + 9, 1, 1, 4, 0}));
    CHECK_EQ_U64(test, add(3, (keyuse_use){START + 10, 1, 3, 0}), KEYUSE_ADDED);
    CHECK(test, equals(nothing));
    CHECK(test, gives_of_three(START + 10, (keyuse_report){START + 10, 1, 1, 3, 0}));
    add(3, (keyuse_use){START + 11, 1, 1, 0});
    add(3, (keyuse_use){START + 12, 1, 4, 0});
    CHECK(test, !keyuse_take(rows, 3, START + 12, &given));
    CHECK_EQ_U64(test, rows[3].open.key, 0);
}

static void t_the_last_use_alone_decides_who_leaves(ctest_t *test) {
    begin();
    add(2, (keyuse_use){START + 1, 1, 2, 0});
    add(2, (keyuse_use){START + 1, 1, 3, 0});
    CHECK_EQ_U64(test, add(2, (keyuse_use){START + 2, 1, 4, 0}), KEYUSE_PUSHED);
    CHECK(test, equals((keyuse_report){START + 1, 1, 1, 2, 0}));
    begin();
    add(2, (keyuse_use){START + 1, 1, 1, 0});
    add(2, (keyuse_use){START + 5, 1, 2, 0});
    CHECK(test, keyuse_take(rows, 2, START + 5, &given) && equals((keyuse_report){START + 1, 1, 1, 1, 0}));
    CHECK(test, keyuse_take(rows, 2, START + 5, &given) && equals((keyuse_report){START + 5, 1, 1, 2, 0}));
    add(2, (keyuse_use){START + 2, 1, 1, 0});
    CHECK_EQ_U64(test, add(2, (keyuse_use){START + 6, 1, 3, 0}), KEYUSE_PUSHED);
    CHECK(test, equals((keyuse_report){START + 2, 1, 1, 1, 0}));
}

static void t_without_room_every_use_is_told(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, add(0, (keyuse_use){START, VERSION, KEY, PLACE}), KEYUSE_PUSHED);
    CHECK(test, equals((keyuse_report){START, 1, VERSION, KEY, PLACE}));
    CHECK(test, !keyuse_take(rows, 0, START, &given));
    CHECK_EQ_U64(test, rows[0].open.key, 0);
}

static void t_every_key_has_room_at_every_place(ctest_t *test) {
    uint32_t pushed = 0;
    uint32_t told = 0;
    begin();
    for (uint16_t key = 1; key <= KEYUSE_KEYS; key++) {
        for (uint16_t place = 0; place < KEYUSE_PLACES; place++) {
            pushed += add(KEYUSE_ROWS, (keyuse_use){START, 1, key, place}) == KEYUSE_ADDED ? 0u : 1u;
        }
    }
    while (told <= KEYUSE_ROWS && keyuse_take(rows, KEYUSE_ROWS, START, &given)) told += given.times;
    CHECK_EQ_U64(test, pushed, 0);
    CHECK_EQ_U64(test, told, 1024);
}

static void t_the_count_of_a_row_never_turns_over(ctest_t *test) {
    begin();
    use_at(START);
    rows[0].open.times = UINT32_MAX;
    CHECK_EQ_U64(test, add(SMALL, (keyuse_use){START + 1, VERSION, KEY, PLACE}), KEYUSE_PUSHED);
    CHECK(test, equals((keyuse_report){START, UINT32_MAX, VERSION, KEY, PLACE}));
    CHECK(test, gives(START + 1, (keyuse_report){START + 1, 1, VERSION, KEY, PLACE}));
}

static void t_the_last_time_is_the_latest(ctest_t *test) {
    begin();
    use_at(START + 5);
    use_at(START + 1);
    CHECK(test, gives(START + 5, (keyuse_report){START + 5, 2, VERSION, KEY, PLACE}));
}

static void t_a_new_row_takes_no_time_from_the_old_one(ctest_t *test) {
    begin();
    add(1, (keyuse_use){START + 5, 1, 1, 0});
    CHECK_EQ_U64(test, add(1, (keyuse_use){START + 3, 1, 2, 0}), KEYUSE_PUSHED);
    CHECK(test, equals((keyuse_report){START + 5, 1, 1, 1, 0}));
    CHECK(test, keyuse_take(rows, 1, START + 5, &given));
    CHECK(test, equals((keyuse_report){START + 3, 1, 1, 2, 0}));
}

static void t_a_clock_that_goes_back_holds_no_row(ctest_t *test) {
    const keyuse_report one = {START, 1, VERSION, KEY, PLACE};
    begin();
    use_at(START);
    CHECK(test, gives(START, one));
    use_at(START - KEYUSE_HOUR_US);
    CHECK(test, gives(START - 1, one));
    use_at(START - 1);
    CHECK(test, gives_nothing(START - 1));
    CHECK(test, gives(START - 1 + KEYUSE_HOUR_US, one));
}

static void t_what_names_no_use_is_refused(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, add(SMALL, (keyuse_use){START, VERSION, 0, PLACE}), KEYUSE_REFUSED);
    CHECK_EQ_U64(test, add(SMALL, (keyuse_use){0, VERSION, KEY, PLACE}), KEYUSE_REFUSED);
    CHECK_EQ_U64(test, add(SMALL, (keyuse_use){-1, VERSION, KEY, PLACE}), KEYUSE_REFUSED);
    CHECK(test, equals(nothing));
    CHECK(test, gives_nothing(START));
    CHECK_EQ_U64(test, add(SMALL, (keyuse_use){1, UINT32_MAX, UINT16_MAX, UINT16_MAX}), KEYUSE_ADDED);
    CHECK(test, gives_nothing(0));
    CHECK(test, gives_nothing(-1));
    CHECK(test, gives(1, (keyuse_report){1, 1, UINT32_MAX, UINT16_MAX, UINT16_MAX}));
}

static void t_the_end_of_a_program_takes_all(ctest_t *test) {
    begin();
    use_at(START);
    add(SMALL, (keyuse_use){START, VERSION, 8, PLACE});
    CHECK(test, gives(START, (keyuse_report){START, 1, VERSION, KEY, PLACE}));
    CHECK(test, gives(START, (keyuse_report){START, 1, VERSION, 8, PLACE}));
    use_at(START + 1);
    add(SMALL, (keyuse_use){START + 2, VERSION, 8, PLACE});
    add(SMALL, (keyuse_use){START + 3, VERSION, 8, PLACE});
    CHECK(test, gives_nothing(START + 3));
    CHECK(test, gives(INT64_MAX, (keyuse_report){START + 1, 1, VERSION, KEY, PLACE}));
    CHECK(test, gives(INT64_MAX, (keyuse_report){START + 3, 2, VERSION, 8, PLACE}));
    CHECK(test, gives_nothing(INT64_MAX));
}

CTEST_SUITE("keyuse",
            {"a_thousand_uses_in_an_hour_give_two_rows", t_a_thousand_uses_in_an_hour_give_two_rows},
            {"the_first_use_is_told_at_once", t_the_first_use_is_told_at_once},
            {"an_unused_key_gives_no_row", t_an_unused_key_gives_no_row},
            {"two_places_are_counted_apart", t_two_places_are_counted_apart},
            {"a_new_version_begins_a_new_row", t_a_new_version_begins_a_new_row},
            {"a_full_table_tells_the_oldest_row_first", t_a_full_table_tells_the_oldest_row_first},
            {"the_last_use_alone_decides_who_leaves", t_the_last_use_alone_decides_who_leaves},
            {"without_room_every_use_is_told", t_without_room_every_use_is_told},
            {"every_key_has_room_at_every_place", t_every_key_has_room_at_every_place},
            {"the_count_of_a_row_never_turns_over", t_the_count_of_a_row_never_turns_over},
            {"the_last_time_is_the_latest", t_the_last_time_is_the_latest},
            {"a_new_row_takes_no_time_from_the_old_one", t_a_new_row_takes_no_time_from_the_old_one},
            {"a_clock_that_goes_back_holds_no_row", t_a_clock_that_goes_back_holds_no_row},
            {"what_names_no_use_is_refused", t_what_names_no_use_is_refused},
            {"the_end_of_a_program_takes_all", t_the_end_of_a_program_takes_all})
