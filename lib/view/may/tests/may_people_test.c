#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/may/tests/may_kit.h"

enum { RECORDS_BYTES = 272 };

static unsigned char records[RECORDS_BYTES];
static const may_person kept = {.person = 9, .flags = 2, .count = 1, .rights = {{.area = 3, .level = 1, .until_s = 7}}};

static may_person *people_full(void) {
    may_person *person = may_kit_person(MAY_IS_ACTIVE);
    for (uint16_t area = 1; area <= 16; area++) may_kit_give(person, area, 1, 0);
    return person;
}

static bool people_reads(const may_person *sent, uint32_t bytes) {
    static may_person got;
    got = kept;
    memcpy(records, sent->rights, sizeof sent->rights);
    return may_person_read(may_kit_wide(), sent, (may_records){.bytes = records, .length = bytes}, &got) && memcmp(&got, sent, sizeof got) == 0;
}

static bool people_keeps_the_old(const may_person *sent, uint32_t bytes) {
    static may_person got;
    got = kept;
    memcpy(records, sent->rights, sizeof sent->rights);
    return !may_person_read(may_kit_wide(), sent, (may_records){.bytes = records, .length = bytes}, &got) && memcmp(&got, &kept, sizeof got) == 0;
}

static void t_lists_of_0_and_16_are_read(ctest_t *test) {
    may_person *none = may_kit_person(MAY_IS_ACTIVE);
    may_person *full = people_full();
    CHECK(test, people_reads(none, 0));
    CHECK(test, people_reads(full, 256));
    CHECK(test, people_keeps_the_old(full, 240));
    CHECK(test, people_keeps_the_old(full, 257));
    CHECK(test, people_keeps_the_old(none, 16));
    full->count = 17;
    CHECK(test, people_keeps_the_old(full, 272));
}

static void t_a_damaged_head_keeps_the_old_list(ctest_t *test) {
    may_person *person = may_kit_holder(1, 2, 0);
    person->person = 0;
    CHECK(test, people_keeps_the_old(person, 16));
    person->person = 129;
    CHECK(test, people_keeps_the_old(person, 16));
    person->person = 128;
    CHECK(test, people_reads(person, 16));
    person->flags = 4;
    CHECK(test, people_keeps_the_old(person, 16));
    person->flags = 3;
    CHECK(test, people_reads(person, 16));
    person->reserved = 1;
    CHECK(test, people_keeps_the_old(person, 16));
}

static bool people_right_kept_out(may_right right) {
    may_person *person = may_kit_person(MAY_IS_ACTIVE);
    may_kit_give(person, 2, 1, 0);
    person->rights[1] = right;
    person->count = 2;
    return people_keeps_the_old(person, 32);
}

static void t_a_damaged_right_keeps_the_old_list(ctest_t *test) {
    CHECK(test, !people_right_kept_out((may_right){.area = 3, .level = 2, .until_s = 5}));
    CHECK(test, people_right_kept_out((may_right){.area = 0, .level = 2}));
    CHECK(test, people_right_kept_out((may_right){.area = 1, .level = 2}));
    CHECK(test, people_right_kept_out((may_right){.area = 2, .level = 2}));
    CHECK(test, people_right_kept_out((may_right){.area = 3, .level = 0}));
    CHECK(test, people_right_kept_out((may_right){.area = 3, .level = 3}));
    CHECK(test, people_right_kept_out((may_right){.area = 3, .level = 2, .reserved = 1}));
    CHECK(test, people_right_kept_out((may_right){.area = 3, .level = 2, .reserved_end = 1}));
    CHECK(test, people_right_kept_out((may_right){.area = 3, .level = 2, .until_s = -1}));
}

static uint32_t people_ways_in(const may_areas *areas, uint16_t area) {
    static may_people people;
    static may_person got;
    may_person *person = may_kit_holder(area, 2, 0);
    memcpy(records, person->rights, 16);
    uint32_t ways = may_person_read(areas, person, (may_records){.bytes = records, .length = 16}, &got) ? 1 : 0;
    if (may_people_put(areas, &people, person)) ways++;
    if (may_person_write(areas, person, records, 16) == 16) ways++;
    return ways;
}

static void t_a_right_to_an_area_without_a_row_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, people_ways_in(may_kit_areas(KIT_NONE_ARMED), 3), 3);
    CHECK_EQ_U64(test, people_ways_in(may_kit_areas(KIT_NONE_ARMED), 4), 0);
    CHECK_EQ_U64(test, people_ways_in(may_kit_areas(KIT_ALL_ARMED), 4), 0);
    CHECK_EQ_U64(test, people_ways_in(may_kit_wide(), 16), 3);
    CHECK_EQ_U64(test, people_ways_in(may_kit_wide(), 17), 0);
    CHECK_EQ_U64(test, people_ways_in(NULL, 3), 0);
}

static bool people_end_kept_out(int64_t until_s) {
    static may_people people;
    may_person *person = may_kit_holder(3, 2, until_s);
    bool put = may_people_put(may_kit_wide(), &people, person);
    uint32_t written = may_person_write(may_kit_wide(), person, records, 16);
    bool out = people_right_kept_out((may_right){.area = 3, .level = 2, .until_s = until_s});
    return !put && written == 0 && out;
}

static void t_an_end_that_cannot_be_seconds_is_refused(ctest_t *test) {
    may_person *last = may_kit_holder(3, 2, 4102444799);
    CHECK_EQ_I64(test, MAY_UNTIL_MOST_S, 4102444799);
    CHECK(test, people_reads(last, 16));
    CHECK_EQ_U64(test, may_person_write(may_kit_wide(), last, records, 16), 16);
    CHECK(test, people_end_kept_out(4102444800));
    CHECK(test, people_end_kept_out(1798797600000));
    CHECK(test, people_end_kept_out(1798797600000000));
    CHECK(test, people_end_kept_out(INT64_MAX));
    CHECK(test, people_end_kept_out(-1));
}

static void t_missing_places_are_refused(ctest_t *test) {
    may_records given = {.bytes = records, .length = 16};
    may_person *person = may_kit_holder(1, 2, 0);
    static may_person got;
    CHECK(test, !may_person_read(may_kit_wide(), NULL, given, &got));
    CHECK(test, !may_person_read(may_kit_wide(), person, (may_records){.length = 16}, &got));
    CHECK(test, !may_person_read(may_kit_wide(), person, given, NULL));
    CHECK_EQ_U64(test, may_person_write(may_kit_wide(), NULL, records, 16), 0);
    CHECK_EQ_U64(test, may_person_write(may_kit_wide(), person, NULL, 16), 0);
    CHECK(test, !may_people_put(may_kit_wide(), NULL, person));
    CHECK(test, may_people_find(NULL, 1) == NULL);
}

static void t_what_is_written_is_read_back(ctest_t *test) {
    may_person *full = people_full();
    static may_person got;
    CHECK_EQ_U64(test, may_person_write(may_kit_wide(), full, records, 255), 0);
    CHECK_EQ_U64(test, may_person_write(may_kit_wide(), full, records, 256), 256);
    CHECK(test, may_person_read(may_kit_wide(), full, (may_records){.bytes = records, .length = 256}, &got));
    CHECK_EQ_MEM(test, &got, sizeof got, full, sizeof *full);
    full->rights[4].level = 3;
    CHECK_EQ_U64(test, may_person_write(may_kit_wide(), full, records, 256), 0);
}

static void t_the_book_holds_people_1_to_128(ctest_t *test) {
    static may_people people;
    may_person *person = may_kit_holder(1, 2, 0);
    CHECK(test, may_people_find(&people, 128) == NULL);
    person->person = 128;
    CHECK(test, may_people_put(may_kit_wide(), &people, person));
    CHECK(test, may_people_find(&people, 128) == &people.people[127]);
    CHECK(test, may_people_find(&people, 127) == NULL);
    CHECK(test, may_people_find(&people, 0) == NULL);
    CHECK(test, may_people_find(&people, 129) == NULL);
    CHECK_EQ_U64(test, people.ignored, 0);
}

static void t_a_list_the_book_refuses_is_counted(ctest_t *test) {
    static may_people people;
    may_person *person = may_kit_holder(1, 2, 0);
    person->person = 129;
    CHECK(test, !may_people_put(may_kit_wide(), &people, person));
    person->person = 0;
    CHECK(test, !may_people_put(may_kit_wide(), &people, person));
    CHECK(test, !may_people_put(may_kit_wide(), &people, NULL));
    CHECK_EQ_U64(test, people.ignored, 3);
    people.ignored = UINT32_MAX;
    CHECK(test, !may_people_put(may_kit_wide(), &people, NULL));
    CHECK_EQ_U64(test, people.ignored, UINT32_MAX);
}

static void t_a_new_list_replaces_the_whole_old_one(ctest_t *test) {
    static may_people people;
    may_person *full = people_full();
    may_person *none = may_kit_person(MAY_IS_ACTIVE);
    CHECK(test, may_people_put(may_kit_wide(), &people, full));
    CHECK(test, may_people_put(may_kit_wide(), &people, none));
    CHECK_EQ_MEM(test, may_people_find(&people, 4), sizeof *none, none, sizeof *none);
}

CTEST_SUITE("may_people",
    { "lists_of_0_and_16_are_read", t_lists_of_0_and_16_are_read },
    { "a_damaged_head_keeps_the_old_list", t_a_damaged_head_keeps_the_old_list },
    { "a_damaged_right_keeps_the_old_list", t_a_damaged_right_keeps_the_old_list },
    { "a_right_to_an_area_without_a_row_is_refused", t_a_right_to_an_area_without_a_row_is_refused },
    { "an_end_that_cannot_be_seconds_is_refused", t_an_end_that_cannot_be_seconds_is_refused },
    { "missing_places_are_refused", t_missing_places_are_refused },
    { "what_is_written_is_read_back", t_what_is_written_is_read_back },
    { "the_book_holds_people_1_to_128", t_the_book_holds_people_1_to_128 },
    { "a_list_the_book_refuses_is_counted", t_a_list_the_book_refuses_is_counted },
    { "a_new_list_replaces_the_whole_old_one", t_a_new_list_replaces_the_whole_old_one })
