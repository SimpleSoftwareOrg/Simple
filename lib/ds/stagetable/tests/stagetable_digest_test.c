#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/stagetable/stagetable.h"
#include "lib/ds/stagetable/tests/stagetable_kit.h"

static stagetable_kit_copy g_copy;
static uint8_t g_before[STAGETABLE_DIGEST_BYTES];

static void begin(ctest_t *test) {
    stagetable_kit_take(&g_copy, STAGETABLE_SMALL);
    CHECK(test, stagetable_digest(&g_copy.table, g_before));
}

static void changed(ctest_t *test) {
    uint8_t after[STAGETABLE_DIGEST_BYTES];
    CHECK(test, stagetable_digest(&g_copy.table, after));
    CHECK(test, memcmp(g_before, after, sizeof after) != 0);
    memcpy(g_before, after, sizeof after);
}

static void t_each_table_has_its_own(ctest_t *test) {
    uint8_t digests[STAGETABLE_KINDS][STAGETABLE_DIGEST_BYTES];
    uint8_t again[STAGETABLE_DIGEST_BYTES];
    for (uint32_t kind = STAGETABLE_FULL; kind < STAGETABLE_KINDS; kind++) {
        CHECK(test, stagetable_digest(stagetable_of((stagetable_kind)kind), digests[kind]));
        CHECK(test, stagetable_digest(stagetable_of((stagetable_kind)kind), again));
        CHECK(test, memcmp(digests[kind], again, sizeof again) == 0);
        for (uint32_t other = STAGETABLE_FULL; other < kind; other++) {
            CHECK(test, memcmp(digests[kind], digests[other], sizeof again) != 0);
        }
    }
}

static void t_every_field_of_a_row_counts(ctest_t *test) {
    stagetable_row *row;
    begin(test);
    row = stagetable_kit_find(&g_copy, STAGETABLE_REPAIR);
    row->stage = STAGETABLE_BUILD;
    changed(test);
    row->name = "build";
    changed(test);
    row->worker = STAGETABLE_PERSON;
    changed(test);
    row->doer = "builder";
    changed(test);
    row->gets = STAGETABLE_WORDS;
    changed(test);
    row->gives = STAGETABLE_REPORT;
    changed(test);
    row->follow[STAGETABLE_NO_CHANGE] = STAGETABLE_READERS;
    changed(test);
    row->undone = STAGETABLE_AGAIN;
    changed(test);
    row->asker = STAGETABLE_ITEMS_ASK;
    changed(test);
    row->silence_minutes = UINT32_MAX;
    changed(test);
    row->beside[STAGETABLE_BESIDE_MOST - 1] = STAGETABLE_READERS;
    changed(test);
    row->beside_without_screen[STAGETABLE_BESIDE_MOST - 1] = STAGETABLE_READERS;
    changed(test);
}

static void t_every_field_of_a_table_counts(ctest_t *test) {
    begin(test);
    g_copy.table.work = STAGETABLE_READERS;
    changed(test);
    g_copy.table.grows.kind = STAGETABLE_PART;
    changed(test);
    g_copy.table.grows.stage = STAGETABLE_DESIGN;
    changed(test);
    g_copy.table.own.count--;
    changed(test);
    g_copy.table.last = (stagetable_rows){g_copy.rows + g_copy.table.own.count, 1};
    changed(test);
}

static void t_a_letter_cannot_move_between_two_texts(ctest_t *test) {
    begin(test);
    g_copy.rows[0].name = "ab";
    g_copy.rows[0].doer = "c";
    changed(test);
    g_copy.rows[0].name = "a";
    g_copy.rows[0].doer = "bc";
    changed(test);
}

CTEST_SUITE("stagetable_digest",
            {"each_table_has_its_own_digest", t_each_table_has_its_own},
            {"every_field_of_a_row_counts", t_every_field_of_a_row_counts},
            {"every_field_of_a_table_counts", t_every_field_of_a_table_counts},
            {"a_letter_cannot_move_between_two_texts", t_a_letter_cannot_move_between_two_texts})
