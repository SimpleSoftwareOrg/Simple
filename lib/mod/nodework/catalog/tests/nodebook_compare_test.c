#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/nodework/catalog/nodebook_book.h"

enum { PHASES = 6, SHOWN = 4, DIGEST_FILL = 0x5A, OTHER_FILL = 0x5B, OTHER_EPOCH = 2 };

typedef struct expected_row {
    uint8_t phase;
    nodebook_action by_shown[SHOWN];
    nodebook_action other_digest;
} expected_row;

static const expected_row table[PHASES] = {
    {NODEBOOK_ORDERED, {NODEBOOK_RUN, NODEBOOK_RUN, NODEBOOK_START, NODEBOOK_STORE}, NODEBOOK_REFUSE},
    {NODEBOOK_STARTED, {NODEBOOK_LOSE, NODEBOOK_LOSE, NODEBOOK_NOTHING, NODEBOOK_STORE}, NODEBOOK_LOSE},
    {NODEBOOK_STOPPING, {NODEBOOK_STOP, NODEBOOK_STOP, NODEBOOK_START_AND_STOP, NODEBOOK_STORE}, NODEBOOK_REFUSE},
    {NODEBOOK_STOPPING_STARTED, {NODEBOOK_LOSE, NODEBOOK_LOSE, NODEBOOK_STOP, NODEBOOK_STORE}, NODEBOOK_LOSE},
    {NODEBOOK_CLOSED, {NODEBOOK_RELEASE, NODEBOOK_STOP, NODEBOOK_STOP, NODEBOOK_FORGET}, NODEBOOK_NOTHING},
    {NODEBOOK_FREE, {NODEBOOK_RELEASE, NODEBOOK_STOP, NODEBOOK_STOP, NODEBOOK_FORGET}, NODEBOOK_NOTHING},
};

static nodebook_try row_in(uint8_t phase) {
    nodebook_try row = {.key = {.seq = 7, .cluster = 1, .epoch = NODEBOOK_EPOCH}, .job = 3, .phase = phase};
    memset(row.spec_digest, DIGEST_FILL, sizeof row.spec_digest);
    return row;
}

static nodework_seen seen_in(uint8_t phase, int digest_fill) {
    nodework_seen seen = {.key = {.seq = 7, .cluster = 1, .epoch = NODEBOOK_EPOCH}, .phase = phase};
    if (phase == NODEWORK_ENDED) seen.cause = NODEWORK_CAUSE_EXIT;
    memset(seen.spec_digest, digest_fill, sizeof seen.spec_digest);
    return seen;
}

static void t_every_pair_has_the_action_of_the_table(ctest_t *test) {
    for (uint32_t index = 0; index < PHASES; index++) {
        nodebook_try row = row_in(table[index].phase);
        CHECK_EQ_I64(test, nodebook_compare(&row, NULL), table[index].by_shown[0]);
        for (uint8_t shown = NODEWORK_ACCEPTED; shown < SHOWN; shown++) {
            nodework_seen seen = seen_in(shown, DIGEST_FILL);
            CHECK_EQ_I64(test, nodebook_compare(&row, &seen), table[index].by_shown[shown]);
        }
    }
}

static void t_no_row_is_compared_like_a_closed_one(ctest_t *test) {
    nodebook_try closed = row_in(NODEBOOK_CLOSED);
    CHECK_EQ_I64(test, nodebook_compare(NULL, NULL), NODEBOOK_RELEASE);
    for (uint8_t shown = NODEWORK_ACCEPTED; shown < SHOWN; shown++) {
        nodework_seen seen = seen_in(shown, DIGEST_FILL);
        CHECK_EQ_I64(test, nodebook_compare(NULL, &seen), nodebook_compare(&closed, &seen));
    }
}

static void t_another_digest_closes_only_an_open_try(ctest_t *test) {
    for (uint32_t index = 0; index < PHASES; index++) {
        nodebook_try row = row_in(table[index].phase);
        bool open = nodebook_try_open(&row);
        for (uint8_t shown = NODEWORK_ACCEPTED; shown < SHOWN; shown++) {
            nodework_seen seen = seen_in(shown, OTHER_FILL);
            nodebook_action expected = open ? table[index].other_digest : table[index].by_shown[shown];
            CHECK_EQ_I64(test, nodebook_compare(&row, &seen), expected);
            seen = seen_in(shown, DIGEST_FILL);
            seen.spec_digest[NODEWORK_DIGEST_BYTES - 1] = OTHER_FILL;
            CHECK_EQ_I64(test, nodebook_compare(&row, &seen), expected);
        }
    }
}

static void t_an_empty_digest_on_either_side_counts_as_equal(ctest_t *test) {
    for (uint32_t index = 0; index < PHASES; index++) {
        nodebook_try row = row_in(table[index].phase);
        nodebook_try unknown = row_in(table[index].phase);
        memset(unknown.spec_digest, 0, sizeof unknown.spec_digest);
        for (uint8_t shown = NODEWORK_ACCEPTED; shown < SHOWN; shown++) {
            nodework_seen seen = seen_in(shown, 0);
            CHECK_EQ_I64(test, nodebook_compare(&row, &seen), table[index].by_shown[shown]);
            seen = seen_in(shown, OTHER_FILL);
            CHECK_EQ_I64(test, nodebook_compare(&unknown, &seen), table[index].by_shown[shown]);
        }
    }
}

static void t_a_try_seen_started_is_never_ordered_again(ctest_t *test) {
    static const uint8_t started[] = {NODEBOOK_STARTED, NODEBOOK_STOPPING_STARTED};
    static const int fills[] = {DIGEST_FILL, OTHER_FILL, 0};
    for (uint32_t index = 0; index < sizeof started; index++) {
        nodebook_try row = row_in(started[index]);
        CHECK(test, nodebook_compare(&row, NULL) != NODEBOOK_RUN);
        for (uint32_t fill = 0; fill < sizeof fills / sizeof fills[0]; fill++) {
            for (uint8_t shown = NODEWORK_ACCEPTED; shown < SHOWN; shown++) {
                nodework_seen seen = seen_in(shown, fills[fill]);
                CHECK(test, nodebook_compare(&row, &seen) != NODEBOOK_RUN);
            }
        }
    }
}

static void t_a_key_of_another_epoch_gives_nothing(ctest_t *test) {
    for (uint32_t index = 0; index < PHASES; index++) {
        nodebook_try row = row_in(table[index].phase);
        for (uint8_t shown = NODEWORK_ACCEPTED; shown < SHOWN; shown++) {
            nodework_seen seen = seen_in(shown, DIGEST_FILL);
            seen.key.epoch = OTHER_EPOCH;
            CHECK_EQ_I64(test, nodebook_compare(&row, &seen), NODEBOOK_NOTHING);
            CHECK_EQ_I64(test, nodebook_compare(NULL, &seen), NODEBOOK_NOTHING);
        }
    }
}

static void t_an_end_without_a_cause_closes_an_open_try_as_lost(ctest_t *test) {
    for (uint32_t index = 0; index < PHASES; index++) {
        nodebook_try row = row_in(table[index].phase);
        nodework_seen seen = seen_in(NODEWORK_ENDED, DIGEST_FILL);
        seen.cause = NODEWORK_CAUSE_NONE;
        CHECK_EQ_I64(test, nodebook_compare(&row, &seen),
                     nodebook_try_open(&row) ? NODEBOOK_LOSE : NODEBOOK_FORGET);
    }
}

static void t_only_exit_wall_memory_and_disk_are_a_result(ctest_t *test) {
    static const bool expected[] = {false, true, true, false, true, true, false, false, false};
    for (uint8_t cause = NODEWORK_CAUSE_NONE; cause < sizeof expected; cause++) {
        CHECK_EQ_I64(test, nodebook_cause_is_result(cause), expected[cause]);
    }
}

CTEST_SUITE("nodebook_compare",
            {"every_pair_has_the_action_of_the_table", t_every_pair_has_the_action_of_the_table},
            {"no_row_is_compared_like_a_closed_one", t_no_row_is_compared_like_a_closed_one},
            {"another_digest_closes_only_an_open_try", t_another_digest_closes_only_an_open_try},
            {"an_empty_digest_on_either_side_counts_as_equal", t_an_empty_digest_on_either_side_counts_as_equal},
            {"a_try_seen_started_is_never_ordered_again", t_a_try_seen_started_is_never_ordered_again},
            {"a_key_of_another_epoch_gives_nothing", t_a_key_of_another_epoch_gives_nothing},
            {"an_end_without_a_cause_closes_an_open_try_as_lost", t_an_end_without_a_cause_closes_an_open_try_as_lost},
            {"only_exit_wall_memory_and_disk_are_a_result", t_only_exit_wall_memory_and_disk_are_a_result})
