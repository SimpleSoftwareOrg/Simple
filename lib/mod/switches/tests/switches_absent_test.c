#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/switches/tests/switches_bench.h"

enum { HOME = 826, TENTH = 1000, STEPS = 10 };

typedef enum { FULL = 0, OLDER, NONE, TABLES } table_name;

typedef struct day_step {
    const char *name;
    uint32_t value;
    int32_t day;
    table_name table;
    uint8_t set;
} day_step;

static const int64_t day_us = 86400000000;
static const switches_code older_codes[] = {{"new_till", "The till shows the change as pictures.", false}};
static const switches_table older = {.codes = older_codes, .count = 1};
static const switches_table none = {.codes = NULL, .count = 0};
static const switches_entry *offered[SWITCHES_MOST];
static switches_new list[SWITCHES_MOST];
static core_str_t dropped[SWITCHES_DROPPED_NAMES + 1];
static switches_book before;

static const day_step steps[STEPS] = {
    {.name = "door_sign", .set = SWITCHES_OFF, .day = 1},
    {.name = "cheaper_tea", .set = SWITCHES_ONE_PERSON, .day = 2},
    {.table = OLDER, .day = 3},
    {.name = "cheaper_tea", .set = SWITCHES_ALL, .table = OLDER, .day = 4},
    {.name = "new_till", .set = SWITCHES_ALL, .table = OLDER, .day = 5},
    {.table = NONE, .day = 6},
    {.name = "new_till", .set = SWITCHES_OFF, .table = NONE, .day = 6},
    {.table = FULL, .day = 7},
    {.name = "cheaper_tea", .set = SWITCHES_SHARE, .value = TENTH, .day = 8},
    {.table = OLDER, .day = 9},
};

static const switches_entry *find(const char *name) {
    return switches_find(switches_bench_book(), core_str_from_cstr(name));
}

static bool is_absent(const char *name) {
    const switches_entry *entry = find(name);
    return entry != NULL && entry->absent;
}

static bool stands(const char *name, uint8_t state) {
    const switches_entry *entry = find(name);
    return entry != NULL && entry->state == state;
}

static bool nobody_has(const char *name) {
    return !switches_bench_on(name, SWITCHES_BENCH_PERSON) && !switches_bench_on(name, 1) && !switches_bench_on(name, 0);
}

static bool restart(const switches_table *table, int64_t day) {
    return switches_bench_restart(table, switches_bench_t0 + day * day_us);
}

static bool same_as_before(void) {
    return memcmp(&before, switches_bench_book(), sizeof before) == 0;
}

static void t_a_switch_turned_off_stays_off_after_a_step_back_and_forward(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_on("door_sign", 1));
    CHECK(test, switches_bench_set("door_sign", SWITCHES_OFF, 0, 0));
    before = *switches_bench_book();
    CHECK(test, restart(&older, 0));
    CHECK(test, is_absent("door_sign") && !is_absent("new_till"));
    CHECK(test, restart(&switches_bench_table, 0));
    CHECK(test, nobody_has("door_sign"));
    CHECK(test, same_as_before());
}

static void t_an_empty_table_loses_no_setting(ctest_t *test) {
    switches_set country = switches_bench_order(SWITCHES_ONE_PROPERTY, 0, HOME);
    country.property = SWITCHES_SHOP_COUNTRY;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK_EQ_I64(test, switches_bench_set_with(&country, "cheaper_tea", switches_bench_t0), EVTEST_OK);
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_SHARE, 0, TENTH));
    CHECK(test, switches_bench_set("new_till", SWITCHES_ALL, 0, 0));
    CHECK(test, switches_bench_set("door_sign", SWITCHES_OFF, 0, 0));
    before = *switches_bench_book();
    CHECK(test, restart(&none, 0));
    CHECK_EQ_U64(test, switches_bench_book()->count, 3);
    CHECK(test, restart(&switches_bench_table, 0));
    CHECK(test, same_as_before());
    CHECK_EQ_U64(test, before.entries[0].person, SWITCHES_BENCH_PERSON);
    CHECK_EQ_U64(test, before.entries[0].value, HOME);
    CHECK_EQ_U64(test, before.entries[0].parts, TENTH);
}

static void t_an_absent_switch_answers_no_and_is_not_listed(ctest_t *test) {
    const switches_asker asker = {.customer = SWITCHES_BENCH_PERSON};
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK(test, switches_bench_set("new_till", SWITCHES_ALL, 0, 0));
    CHECK_EQ_U64(test, switches_for(switches_bench_book(), &asker, list, SWITCHES_MOST), 1);
    CHECK_EQ_U64(test, switches_to_take_out(switches_bench_book(), INT64_MAX, offered, SWITCHES_MOST), 2);
    CHECK(test, restart(&none, 0));
    CHECK(test, nobody_has("cheaper_tea"));
    CHECK(test, nobody_has("new_till"));
    CHECK(test, nobody_has("door_sign"));
    CHECK_EQ_U64(test, switches_for(switches_bench_book(), &asker, list, SWITCHES_MOST), 0);
    CHECK_EQ_U64(test, switches_to_take_out(switches_bench_book(), INT64_MAX, offered, SWITCHES_MOST), 0);
}

static void t_off_is_allowed_for_an_absent_switch_and_stands_after_the_step(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_ALL, 0, 0));
    CHECK(test, restart(&older, 1));
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_OFF, 0, 0));
    CHECK(test, switches_bench_set("door_sign", SWITCHES_OFF, 0, 0));
    CHECK(test, is_absent("cheaper_tea"));
    CHECK(test, restart(&switches_bench_table, 2));
    CHECK(test, nobody_has("cheaper_tea") && nobody_has("door_sign"));
    CHECK_EQ_U64(test, switches_bench_book()->refused, 0);
}

static void t_on_for_an_absent_switch_is_refused(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, restart(&older, 0));
    for (uint8_t state = SWITCHES_ONE_PERSON; state <= SWITCHES_ALL; state++) {
        const switches_set event = switches_bench_order(state, SWITCHES_BENCH_PERSON, TENTH);
        before = *switches_bench_book();
        CHECK_EQ_I64(test, switches_may_set(&before, &event, core_str_from_cstr("cheaper_tea")), SWITCHES_IS_ABSENT);
        CHECK_EQ_I64(test, switches_bench_set_with(&event, "cheaper_tea", switches_bench_t0), EVTEST_OK);
        before.refused++;
        CHECK(test, same_as_before());
    }
    CHECK_EQ_U64(test, switches_bench_book()->refused, 4);
}

static void t_the_list_shows_absent_switches_with_their_setting(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK(test, restart(&older, 0));
    CHECK_EQ_U64(test, switches_list(switches_bench_book(), offered, SWITCHES_MOST), 3);
    CHECK(test, offered[0] == find("cheaper_tea") && offered[0]->absent);
    CHECK_EQ_U64(test, offered[0]->person, SWITCHES_BENCH_PERSON);
    CHECK(test, offered[1] == find("new_till") && !offered[1]->absent);
    CHECK_EQ_U64(test, switches_list(switches_bench_book(), offered, 2), 2);
}

static void t_the_person_keeps_it_after_a_step_back(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("cheaper_tea", SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK(test, restart(&older, 1));
    CHECK(test, restart(&switches_bench_table, 2));
    CHECK(test, switches_bench_on("cheaper_tea", SWITCHES_BENCH_PERSON));
    CHECK(test, !switches_bench_on("cheaper_tea", SWITCHES_BENCH_PERSON + 1) && !switches_bench_on("cheaper_tea", 0));
    CHECK_EQ_U64(test, find("cheaper_tea")->question, SWITCHES_BENCH_QUESTION);
    CHECK_EQ_U64(test, find("cheaper_tea")->set_by, SWITCHES_BENCH_SETTER);
    CHECK_EQ_I64(test, find("cheaper_tea")->set_us, switches_bench_t0);
}

static void t_a_full_book_drops_what_stood_as_declared_first(ctest_t *test) {
    const switches_table first = switches_bench_many(0, SWITCHES_MOST);
    const switches_table most = switches_bench_many(1, SWITCHES_MOST - 2);
    const switches_table second = switches_bench_many(1, SWITCHES_MOST);
    CHECK(test, switches_bench_open(&first));
    CHECK(test, switches_bench_set("s0_0", SWITCHES_OFF, 0, 0));
    CHECK(test, switches_bench_set("s0_1", SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0));
    CHECK(test, restart(&most, 0));
    CHECK_EQ_U64(test, switches_bench_book()->count, SWITCHES_MOST);
    CHECK_EQ_U64(test, switches_bench_book()->dropped, 0);
    CHECK(test, stands("s0_0", SWITCHES_OFF) && stands("s0_1", SWITCHES_ONE_PERSON));
    CHECK(test, find("s0_2") == NULL);
    CHECK(test, restart(&second, 0));
    CHECK_EQ_U64(test, switches_bench_book()->dropped, 2);
    CHECK(test, stands("s1_127", SWITCHES_NEVER_SET));
}

static void t_the_row_absent_longest_goes_first(ctest_t *test) {
    const switches_table first = switches_bench_many(0, SWITCHES_MOST);
    const switches_table half = switches_bench_many(0, SWITCHES_MOST / 2);
    const switches_table others = switches_bench_many(1, 10);
    CHECK(test, switches_bench_open(&first));
    CHECK(test, restart(&half, 0));
    CHECK(test, restart(&others, 0));
    CHECK(test, find("s0_0") != NULL && find("s0_63") != NULL);
    CHECK(test, find("s0_64") == NULL && find("s0_73") == NULL);
    CHECK(test, find("s0_74") != NULL && find("s0_127") != NULL);
}

static void t_a_switch_that_comes_back_is_not_pushed_out_by_a_new_one(ctest_t *test) {
    static const switches_code codes[] = {{"new", "A new one.", false}, {"s0_0", "One of many.", false}};
    const switches_table first = switches_bench_many(0, SWITCHES_MOST);
    const switches_table mixed = {.codes = codes, .count = 2};
    CHECK(test, switches_bench_open(&first));
    for (uint32_t index = 0; index < SWITCHES_MOST; index++) {
        CHECK(test, switches_bench_set(first.codes[index].name, SWITCHES_ALL, 0, 0));
    }
    CHECK(test, restart(&none, 0));
    CHECK(test, restart(&mixed, 0));
    CHECK(test, switches_bench_on("s0_0", 1) && find("new") != NULL);
    CHECK(test, find("s0_1") == NULL && find("s0_2") != NULL);
    CHECK_EQ_U64(test, switches_bench_book()->finished, 1);
}

static void t_an_absent_row_goes_after_400_days(ctest_t *test) {
    const int64_t end_us = switches_bench_t0 + SWITCHES_ABSENT_DAYS * day_us;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("door_sign", SWITCHES_OFF, 0, 0));
    CHECK(test, restart(&older, 0));
    CHECK(test, switches_bench_restart(&older, end_us - 1));
    CHECK_EQ_U64(test, switches_bench_book()->count, 3);
    CHECK(test, switches_bench_restart(&older, end_us));
    CHECK_EQ_U64(test, switches_bench_book()->count, 2);
    CHECK(test, find("cheaper_tea") == NULL && stands("door_sign", SWITCHES_OFF));
    CHECK_EQ_U64(test, switches_bench_book()->dropped, 0);
}

static void t_off_on_the_399th_day_of_an_absence_stays(ctest_t *test) {
    const switches_set off = switches_bench_order(SWITCHES_OFF, 0, 0);
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, restart(&older, 0));
    CHECK_EQ_I64(test, switches_bench_set_with(&off, "door_sign", switches_bench_t0 + 399 * day_us), EVTEST_OK);
    CHECK(test, restart(&older, 400));
    CHECK(test, restart(&switches_bench_table, 401));
    CHECK(test, nobody_has("door_sign"));
}

static void t_a_start_with_a_clock_of_1970_loses_no_setting(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("door_sign", SWITCHES_OFF, 0, 0));
    CHECK(test, switches_bench_restart(&older, 1000000));
    CHECK(test, switches_bench_restart(&older, switches_bench_t0 + 60000000));
    CHECK(test, restart(&switches_bench_table, 1));
    CHECK(test, nobody_has("door_sign"));
}

static bool same_setting(const char *name) {
    static switches_entry was;
    static switches_entry now;
    was = *switches_find(&before, core_str_from_cstr(name));
    now = *find(name);
    was.fully_on_us = 0;
    now.fully_on_us = 0;
    return memcmp(&was, &now, sizeof was) == 0;
}

static bool set_each_kind(void) {
    return switches_bench_set("cheaper_tea", SWITCHES_ONE_PERSON, SWITCHES_BENCH_PERSON, 0) &&
           switches_bench_set("cheaper_tea", SWITCHES_SHARE, 0, TENTH) && switches_bench_set("new_till", SWITCHES_ALL, 0, 0) &&
           switches_bench_set("door_sign", SWITCHES_OFF, 0, 0);
}

static void t_clocks_that_jump_at_every_start_lose_no_setting(ctest_t *test) {
    static const int64_t clocks[] = {1, INT64_MAX, INT64_MIN, INT64_MIN + 1, 1798106400000000, 1, INT64_MAX, 1798106400000000};
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, set_each_kind());
    before = *switches_bench_book();
    for (uint32_t index = 0; index < sizeof clocks / sizeof clocks[0]; index++) {
        CHECK(test, switches_bench_restart(index % 3 == 1 ? &older : &none, clocks[index]));
    }
    CHECK(test, switches_bench_restart(&switches_bench_table, 1));
    CHECK(test, same_setting("cheaper_tea") && same_setting("door_sign"));
    CHECK(test, stands("new_till", SWITCHES_NEVER_SET));
}

static void t_what_was_dropped_leaves_no_bytes_behind(ctest_t *test) {
    static const switches_entry empty;
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, restart(&older, 0));
    CHECK(test, restart(&older, SWITCHES_ABSENT_DAYS));
    CHECK_EQ_U64(test, switches_bench_book()->count, 1);
    for (uint32_t index = 1; index < 4; index++) {
        CHECK_EQ_I64(test, memcmp(&switches_bench_book()->entries[index], &empty, sizeof empty), 0);
    }
}

static void t_off_set_while_absent_goes_after_what_was_left_alone(ctest_t *test) {
    const switches_table first = switches_bench_many(0, SWITCHES_MOST);
    const switches_table others = switches_bench_many(1, SWITCHES_MOST - 1);
    CHECK(test, switches_bench_open(&first));
    CHECK(test, switches_bench_set("s0_0", SWITCHES_OFF, 0, 0));
    CHECK(test, switches_bench_set("s0_1", SWITCHES_OFF, 0, 0));
    CHECK(test, restart(&none, 0));
    CHECK(test, switches_bench_set("s0_0", SWITCHES_OFF, 0, 0));
    CHECK(test, restart(&others, 0));
    CHECK(test, stands("s0_0", SWITCHES_OFF) && find("s0_1") == NULL);
    CHECK_EQ_U64(test, switches_bench_book()->dropped, 1);
    CHECK_EQ_U64(test, switches_last_dropped(switches_bench_book(), dropped, SWITCHES_DROPPED_NAMES), 1);
    CHECK(test, core_str_eq(dropped[0], core_str_from_cstr("s0_1")));
}

static void t_an_absent_row_stays_while_no_time_is_known(ctest_t *test) {
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_restart(&none, INT64_MIN));
    CHECK(test, restart(&none, 500));
    CHECK_EQ_U64(test, switches_bench_book()->count, 3);
    CHECK(test, switches_bench_restart(&none, INT64_MIN));
    CHECK_EQ_U64(test, switches_bench_book()->count, 3);
    CHECK(test, restart(&none, 899));
    CHECK_EQ_U64(test, switches_bench_book()->count, 3);
    CHECK(test, restart(&none, 900));
    CHECK_EQ_U64(test, switches_bench_book()->count, 0);
    CHECK_EQ_U64(test, switches_bench_book()->dropped, 0);
}

static void t_a_restart_at_every_event_changes_nothing(ctest_t *test) {
    const switches_table *const tables[TABLES] = {&switches_bench_table, &older, &none};
    CHECK(test, switches_bench_open(&switches_bench_table));
    for (uint32_t index = 0; index < STEPS; index++) {
        const day_step *step = &steps[index];
        const switches_set event = switches_bench_order(step->set, SWITCHES_BENCH_PERSON, step->value);
        if (step->set == 0) CHECK(test, restart(tables[step->table], step->day));
        else CHECK_EQ_I64(test, switches_bench_set_with(&event, step->name, switches_bench_t0 + step->day * day_us), EVTEST_OK);
        before = *switches_bench_book();
        CHECK(test, restart(tables[step->table], step->day));
        CHECK(test, same_as_before());
        CHECK(test, restart(tables[step->table], step->day + 1));
        CHECK(test, same_as_before());
    }
    CHECK_EQ_U64(test, before.count, 3);
    CHECK_EQ_U64(test, before.refused, 1);
    CHECK_EQ_U64(test, before.dropped, 0);
    CHECK_EQ_U64(test, before.entries[0].parts, TENTH);
    CHECK_EQ_U64(test, before.entries[2].state, SWITCHES_OFF);
}

static void fold_row_with(uint16_t name_bytes, uint16_t about_bytes, uint8_t starts) {
    static switches_row row;
    const ev_head head = {.time_us = switches_bench_t0};
    const switches_declared one = {.count = 1};
    row = (switches_row){.name = "door_sign", .about = "Open.", .name_bytes = name_bytes, .about_bytes = about_bytes, .starts = starts};
    before = *switches_bench_book();
    switches_book_on_declared(&before, &head, &one, (ev_bytes){.bytes = (const unsigned char *)&row, .len = sizeof row});
}

static void t_a_row_that_is_not_good_is_refused_and_loses_no_setting(ctest_t *test) {
    static const uint16_t bad[][3] = {{0, 5, 2}, {SWITCHES_NAME_MOST + 1, 5, 2}, {9, 0, 2},
                                      {9, SWITCHES_ABOUT_MOST + 1, 2}, {9, 5, 0}, {9, 5, 3}};
    CHECK(test, switches_bench_open(&switches_bench_table));
    CHECK(test, switches_bench_set("door_sign", SWITCHES_OFF, 0, 0));
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        fold_row_with(bad[index][0], bad[index][1], (uint8_t)bad[index][2]);
        CHECK_EQ_U64(test, before.refused, 1);
        CHECK_EQ_U64(test, before.count, 3);
        CHECK(test, before.entries[2].absent && before.entries[2].state == SWITCHES_OFF);
    }
    fold_row_with(9, 5, 2);
    CHECK_EQ_U64(test, before.refused, 0);
    CHECK(test, !before.entries[2].absent);
}

CTEST_SUITE("switches_absent",
            {"a_switch_turned_off_stays_off_after_a_step_back_and_forward",
             t_a_switch_turned_off_stays_off_after_a_step_back_and_forward},
            {"an_empty_table_loses_no_setting", t_an_empty_table_loses_no_setting},
            {"an_absent_switch_answers_no_and_is_not_listed", t_an_absent_switch_answers_no_and_is_not_listed},
            {"off_is_allowed_for_an_absent_switch_and_stands_after_the_step",
             t_off_is_allowed_for_an_absent_switch_and_stands_after_the_step},
            {"on_for_an_absent_switch_is_refused", t_on_for_an_absent_switch_is_refused},
            {"the_list_shows_absent_switches_with_their_setting", t_the_list_shows_absent_switches_with_their_setting},
            {"the_person_keeps_it_after_a_step_back", t_the_person_keeps_it_after_a_step_back},
            {"a_full_book_drops_what_stood_as_declared_first", t_a_full_book_drops_what_stood_as_declared_first},
            {"the_row_absent_longest_goes_first", t_the_row_absent_longest_goes_first},
            {"a_switch_that_comes_back_is_not_pushed_out_by_a_new_one", t_a_switch_that_comes_back_is_not_pushed_out_by_a_new_one},
            {"an_absent_row_goes_after_400_days", t_an_absent_row_goes_after_400_days},
            {"off_on_the_399th_day_of_an_absence_stays", t_off_on_the_399th_day_of_an_absence_stays},
            {"a_start_with_a_clock_of_1970_loses_no_setting", t_a_start_with_a_clock_of_1970_loses_no_setting},
            {"clocks_that_jump_at_every_start_lose_no_setting", t_clocks_that_jump_at_every_start_lose_no_setting},
            {"what_was_dropped_leaves_no_bytes_behind", t_what_was_dropped_leaves_no_bytes_behind},
            {"off_set_while_absent_goes_after_what_was_left_alone", t_off_set_while_absent_goes_after_what_was_left_alone},
            {"an_absent_row_stays_while_no_time_is_known", t_an_absent_row_stays_while_no_time_is_known},
            {"a_restart_at_every_event_changes_nothing", t_a_restart_at_every_event_changes_nothing},
            {"a_row_that_is_not_good_is_refused_and_loses_no_setting", t_a_row_that_is_not_good_is_refused_and_loses_no_setting})
