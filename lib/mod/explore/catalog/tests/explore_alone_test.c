#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/explore/catalog/explore_catalog.h"
#include "lib/mod/explore/catalog/tests/explore_kit.h"

typedef struct need {
    const char *name;
    uint64_t value;
} need;

static unsigned char bytes[EXPLORE_FOUND_BYTES];

static uint64_t value_of(const ev_entry *entry, const char *name) {
    for (size_t index = 0; index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        if (strcmp(field->name, name) == 0) return explore_kit_number(bytes + field->offset, explore_kit_width(field->scalar));
    }
    return 0;
}

static void expect_needs(ctest_t *test, const ev_entry *entry, const need *needs, size_t count) {
    for (size_t index = 0; index < count; index++) {
        const char *missing = value_of(entry, needs[index].name) == needs[index].value ? "" : needs[index].name;
        CHECK_EQ_STR(test, missing, "");
    }
}

static void t_a_find_can_be_played_again_from_its_record(ctest_t *test) {
    static const need needs[] = {
        {"app_digest", 1}, {"screens_digest", 2}, {"old_digest", 3}, {"generator", 4}, {"seed", 5},
        {"way", 6},        {"steps", 7},          {"list_digest", 8}, {"list_bytes", 9}, {"version", 10}, {"target", 11},
    };
    static const explore_found found = {.app_digest = {1}, .screens_digest = {2}, .old_digest = {3}, .generator = 4, .seed = 5,
                                        .way = 6, .steps = 7, .list_digest = {8}, .list_bytes = 9, .version = 10, .target = 11};
    memcpy(bytes, &found, sizeof found);
    expect_needs(test, &explore_found_entry, needs, sizeof needs / sizeof needs[0]);
}

static void t_a_case_alone_makes_a_piece_of_work(ctest_t *test) {
    static const need needs[] = {
        {"project", 1},     {"cause", 2},       {"version", 3},    {"list_digest", 4}, {"list_bytes", 5}, {"found_us", 6},
        {"rule_number", 7}, {"rule_family", 8}, {"name_bytes", 9}, {"rule_bytes", 10}, {"about", 11},     {"rule_part", 12},
        {"target", 13},     {"before", 14},
    };
    static const explore_case_opened opened = {.project = 1, .cause = 2, .version = 3, .list_digest = {4}, .list_bytes = 5,
                                               .found_us = 6, .rule_number = 7, .rule_family = 8, .name_bytes = 9, .rule_bytes = 10,
                                               .about = 11, .rule_part = 12, .target = 13, .before = 14};
    memcpy(bytes, &opened, sizeof opened);
    expect_needs(test, &explore_case_opened_entry, needs, sizeof needs / sizeof needs[0]);
    CHECK_EQ_I64(test, explore_case_opened_entry.tail, EV_TAIL_TEXT);
}

static void t_a_closed_case_alone_finds_its_piece_of_work(ctest_t *test) {
    static const need needs[] = {{"project", 1}, {"cause", 2}, {"said", 3}, {"person", 4}, {"case_number", 5}};
    static const explore_case_closed closed = {.project = 1, .cause = 2, .said = 3, .person = 4, .case_number = 5};
    memcpy(bytes, &closed, sizeof closed);
    expect_needs(test, &explore_case_closed_entry, needs, sizeof needs / sizeof needs[0]);
}

CTEST_SUITE("explore_alone",
            {"a_find_can_be_played_again_from_its_record", t_a_find_can_be_played_again_from_its_record},
            {"a_case_alone_makes_a_piece_of_work", t_a_case_alone_makes_a_piece_of_work},
            {"a_closed_case_alone_finds_its_piece_of_work", t_a_closed_case_alone_finds_its_piece_of_work})
