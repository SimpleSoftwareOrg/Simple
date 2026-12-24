#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/seen/usage_seen.h"

enum { MANY_SLOTS = 1024, FEW_SLOTS = 8 };

static uint64_t keys[MANY_SLOTS];
static uint32_t digests[MANY_SLOTS];
static usage_seen seen;
static usage_answer answer;

static bool start(uint32_t slots, uint32_t capacity) {
    seen = (usage_seen){keys, digests, slots, capacity, 7};
    return usage_seen_start(&seen);
}

static const usage_answer *with(uint8_t harness, uint32_t number, uint64_t tokens) {
    memset(&answer, 0, sizeof answer);
    memcpy(answer.answer_id, "msg_000", 7);
    answer.answer_id[4] = (char)('0' + number / 100 % 10);
    answer.answer_id[5] = (char)('0' + number / 10 % 10);
    answer.answer_id[6] = (char)('0' + number % 10);
    answer.harness = harness;
    answer.known = (1u << USAGE_KINDS) - 1u;
    answer.tokens[USAGE_OUT_TEXT] = tokens;
    return &answer;
}

static void t_an_id_is_new_once_and_then_a_repeat(ctest_t *test) {
    CHECK(test, start(MANY_SLOTS, 700));
    CHECK_EQ_U64(test, seen.count, 0);
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, 1, 5)), USAGE_SEEN_NEW);
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, 1, 5)), USAGE_SEEN_REPEAT);
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, 2, 5)), USAGE_SEEN_NEW);
    CHECK_EQ_U64(test, seen.count, 2);
}

static void t_other_numbers_are_different_and_counted_once(ctest_t *test) {
    uint32_t kind;
    CHECK(test, start(MANY_SLOTS, 700));
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, 1, 5)), USAGE_SEEN_NEW);
    for (kind = 0; kind < USAGE_KINDS; kind++) {
        (void)with(USAGE_CLAUDE, 1, 5);
        answer.tokens[kind] += UINT64_C(1) << 63;
        CHECK_EQ_U64(test, usage_seen_add(&seen, &answer), USAGE_SEEN_DIFFERENT);
    }
    (void)with(USAGE_CLAUDE, 1, 5);
    answer.known = 1u << USAGE_OUT_TEXT;
    CHECK_EQ_U64(test, usage_seen_add(&seen, &answer), USAGE_SEEN_DIFFERENT);
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, 1, 5)), USAGE_SEEN_REPEAT);
    CHECK_EQ_U64(test, seen.count, 1);
}

static void t_the_same_id_of_two_harnesses_is_two_ids(ctest_t *test) {
    CHECK(test, start(MANY_SLOTS, 700));
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, 1, 5)), USAGE_SEEN_NEW);
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_AGY, 1, 5)), USAGE_SEEN_NEW);
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_AGY, 1, 5)), USAGE_SEEN_REPEAT);
}

static void t_a_full_set_still_knows_its_ids(ctest_t *test) {
    uint32_t number;
    CHECK(test, start(MANY_SLOTS, 700));
    for (number = 0; number < 700; number++) {
        CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, number, number)), USAGE_SEEN_NEW);
    }
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, 700, 5)), USAGE_SEEN_FULL);
    CHECK_EQ_U64(test, seen.count, 700);
    for (number = 0; number < 700; number++) {
        CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, number, number)), USAGE_SEEN_REPEAT);
    }
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, 3, 4)), USAGE_SEEN_DIFFERENT);
}

static uint32_t home_of(uint32_t number) {
    uint32_t slot = 0;
    if (!start(FEW_SLOTS, FEW_SLOTS - 1)) return FEW_SLOTS;
    (void)usage_seen_add(&seen, with(USAGE_CLAUDE, number, number));
    while (slot < FEW_SLOTS && keys[slot] == 0) slot++;
    return slot;
}

static void t_ids_on_the_same_slot_are_kept_apart(ctest_t *test) {
    uint32_t same[FEW_SLOTS - 1];
    uint32_t count = 0;
    uint32_t number;
    for (number = 0; number < 1000 && count < FEW_SLOTS - 1; number++) {
        if (home_of(number) == FEW_SLOTS - 1) same[count++] = number;
    }
    CHECK_EQ_U64(test, count, FEW_SLOTS - 1);
    CHECK(test, start(FEW_SLOTS, FEW_SLOTS - 1));
    for (number = 0; number < count; number++) {
        CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, same[number], 5)), USAGE_SEEN_NEW);
    }
    for (number = 0; number < count; number++) {
        CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, same[number], 5)), USAGE_SEEN_REPEAT);
    }
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(USAGE_CLAUDE, same[0] + 1, 5)), USAGE_SEEN_FULL);
}

static void t_an_answer_without_id_or_harness_is_invalid(ctest_t *test) {
    CHECK(test, start(MANY_SLOTS, 700));
    CHECK_EQ_U64(test, usage_seen_add(&seen, with(0, 1, 5)), USAGE_SEEN_INVALID);
    (void)with(USAGE_CLAUDE, 1, 5);
    answer.answer_id[0] = '\0';
    CHECK_EQ_U64(test, usage_seen_add(&seen, &answer), USAGE_SEEN_INVALID);
    memset(answer.answer_id, 'a', sizeof answer.answer_id);
    CHECK_EQ_U64(test, usage_seen_add(&seen, &answer), USAGE_SEEN_INVALID);
    CHECK_EQ_U64(test, seen.count, 0);
}

static void t_a_set_that_cannot_work_does_not_start(ctest_t *test) {
    CHECK(test, start(2, 1));
    CHECK(test, !start(0, 0));
    CHECK(test, !start(1000, 700));
    CHECK(test, !start(MANY_SLOTS, 0));
    CHECK(test, !start(MANY_SLOTS, MANY_SLOTS));
    seen = (usage_seen){NULL, digests, MANY_SLOTS, 700, 0};
    CHECK(test, !usage_seen_start(&seen));
    seen = (usage_seen){keys, NULL, MANY_SLOTS, 700, 0};
    CHECK(test, !usage_seen_start(&seen));
}

CTEST_SUITE("usage_seen", {"an_id_is_new_once_and_then_a_repeat", t_an_id_is_new_once_and_then_a_repeat},
            {"other_numbers_are_different_and_counted_once", t_other_numbers_are_different_and_counted_once},
            {"the_same_id_of_two_harnesses_is_two_ids", t_the_same_id_of_two_harnesses_is_two_ids},
            {"a_full_set_still_knows_its_ids", t_a_full_set_still_knows_its_ids},
            {"ids_on_the_same_slot_are_kept_apart", t_ids_on_the_same_slot_are_kept_apart},
            {"an_answer_without_id_or_harness_is_invalid", t_an_answer_without_id_or_harness_is_invalid},
            {"a_set_that_cannot_work_does_not_start", t_a_set_that_cannot_work_does_not_start})
