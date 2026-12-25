#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/wholeask/tests/wholeask_kit.h"
#include "lib/ds/wholeask/wholeask.h"
#include "lib/sim/simrng/simrng.h"

enum { SETS = 1000, SET_TARGETS = 300, SET_TIME_MS = 100000, REAL_KIND = 256, EIGHT = 8, WIDE_DIGITS = 59, SAVED_BYTES = 256 };

static const wholeask_time eight[EIGHT] = {{500, 3}, {0, 3}, {900, 3}, {100, 3}, {3000, 4}, {0, 4}, {1000, 4}, {300, 3}};
static wholeask_time g_times[WHOLEASK_TARGETS + 1];
static uint32_t g_seen[WHOLEASK_TARGETS + 1];
static wholeask_cut g_before;
static char g_saved[SAVED_BYTES];

static bool each_once(const wholeask_kit *kit) {
    memset(g_seen, 0, sizeof g_seen);
    for (uint32_t part = 0; part < kit->cut.parts; part++) {
        core_str_t words = wholeask_kit_words(kit, part);
        if (words.len == 0) return false;
        while (words.len > 0) {
            uint64_t number = wholeask_kit_next(&words);
            if (number >= kit->given.count) return false;
            g_seen[number]++;
        }
    }
    for (uint32_t index = 0; index < kit->given.count; index++) {
        if (g_seen[index] != 1u) return false;
    }
    return true;
}

static uint64_t length_of(const wholeask_kit *kit, uint32_t part) {
    uint64_t sum_ms = 0;
    core_str_t words = wholeask_kit_words(kit, part);
    while (words.len > 0) sum_ms += kit->times[wholeask_kit_next(&words)].expected_ms;
    return sum_ms;
}

static uint64_t longest_part(const wholeask_kit *kit) {
    uint64_t longest_ms = 0;
    for (uint32_t part = 0; part < kit->cut.parts; part++) {
        uint64_t length_ms = length_of(kit, part);
        if (length_ms > longest_ms) longest_ms = length_ms;
    }
    return longest_ms;
}

static bool nearly_equal(const wholeask_kit *kit) {
    uint64_t sum_ms = 0;
    uint64_t longest_ms = 0;
    uint64_t parts = kit->cut.parts;
    for (uint32_t index = 0; index < kit->given.count; index++) {
        sum_ms += kit->times[index].expected_ms;
        if (kit->times[index].expected_ms > longest_ms) longest_ms = kit->times[index].expected_ms;
    }
    return parts * longest_part(kit) <= sum_ms + (parts - 1u) * longest_ms;
}

static uint32_t draw(simrng_t *random, uint32_t most) {
    return (uint32_t)simrng_below(random, most);
}

static uint32_t draw_times(simrng_t *random, bool all_known) {
    uint32_t count = 1u + draw(random, SET_TARGETS);
    for (uint32_t index = 0; index < count; index++) {
        bool known = draw(random, 4) != 0 || all_known;
        g_times[index].expected_ms = 1u + simrng_below(random, SET_TIME_MS);
        g_times[index].modes = 1u + draw(random, WHOLEASK_KIT_ALL_MODES);
        if (!known) g_times[index].expected_ms = 0;
    }
    return count;
}

static void t_every_target_is_in_exactly_one_part(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, 1276);
    for (uint32_t set = 0; set < SETS; set++) {
        bool all_known = set % 10u == 0;
        uint32_t count = draw_times(&random, all_known);
        uint32_t parts = 1u + draw(&random, BUILDASK_PARTS);
        wholeask_kit *kit = wholeask_kit_case(g_times, count);
        CHECK(test, kit != NULL);
        if (kit == NULL) return;
        parts = parts < count ? parts : count;
        CHECK(test, wholeask_kit_cut(kit, parts));
        CHECK_EQ_U64(test, kit->cut.parts, parts);
        CHECK(test, each_once(kit));
        if (all_known) CHECK(test, nearly_equal(kit));
    }
}

static void check_form(ctest_t *test, const wholeask_kit *kit) {
    for (uint32_t part = 0; part < kit->cut.parts; part++) {
        const buildask_question *question = &kit->cut.questions[part];
        CHECK_EQ_U64(test, question->part, part + 1u);
        CHECK_EQ_U64(test, question->parts, kit->cut.parts);
        CHECK_EQ_U64(test, question->modes, WHOLEASK_KIT_ALL_MODES);
        CHECK_EQ_I64(test, buildask_check(question, &kit->rules), BUILDASK_NO_REASON);
    }
}

static void t_the_cut_is_this_one(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_case(eight, EIGHT);
    CHECK(test, kit != NULL && wholeask_kit_cut(kit, 2));
    if (kit == NULL) return;
    CHECK(test, wholeask_kit_holds(kit, 0, "234"));
    CHECK(test, wholeask_kit_holds(kit, 1, "01567"));
    check_form(test, kit);
    CHECK(test, wholeask_kit_cut(kit, 3));
    CHECK(test, wholeask_kit_holds(kit, 0, "26"));
    CHECK(test, wholeask_kit_holds(kit, 1, "034"));
    CHECK(test, wholeask_kit_holds(kit, 2, "157"));
    check_form(test, kit);
}

static void t_a_part_has_no_key_until_it_is_written(ctest_t *test) {
    static const buildask_digest none = {{0}};
    wholeask_kit *kit = wholeask_kit_case(eight, EIGHT);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    CHECK_EQ_I64(test, wholeask_split(&kit->given, 2, &kit->room, &kit->cut), WHOLEASK_CUT);
    CHECK(test, memcmp(&kit->cut.questions[0].key, &none, sizeof none) == 0);
    CHECK(test, memcmp(&kit->cut.questions[1].key, &none, sizeof none) == 0);
}

static void t_the_same_question_gives_the_same_cut(ctest_t *test) {
    size_t used = 0;
    wholeask_kit *kit = wholeask_kit_case(eight, EIGHT);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    memset(&kit->room, 0xAA, sizeof kit->room);
    CHECK(test, wholeask_kit_cut(kit, 3));
    for (uint32_t part = 0; part < 3u; part++) used += kit->cut.questions[part].targets.len;
    CHECK(test, used < sizeof g_saved);
    memcpy(g_saved, kit->room.lists, sizeof g_saved);
    memcpy(&g_before, &kit->cut, sizeof g_before);
    memset(&kit->room, 0, sizeof kit->room);
    CHECK(test, wholeask_kit_cut(kit, 3));
    CHECK(test, memcmp(g_saved, kit->room.lists, used) == 0);
    CHECK(test, memcmp(&g_before, &kit->cut, sizeof g_before) == 0);
}

static void t_the_longest_part_is_at_most_a_fifth_over_the_mean(ctest_t *test) {
    static const uint64_t longest_ms[] = {0, 0, 5297200, 3531400};
    uint64_t sum_ms = 0;
    for (uint32_t index = 0; index < WHOLEASK_KIT_REAL; index++) {
        uint32_t kind = index / REAL_KIND < 2u ? index / REAL_KIND : 2u;
        g_times[index] = (wholeask_time){wholeask_kit_real[index] * UINT64_C(100), 1u << kind};
        sum_ms += g_times[index].expected_ms;
    }
    wholeask_kit *kit = wholeask_kit_case(g_times, WHOLEASK_KIT_REAL);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    for (uint32_t parts = 2; parts <= BUILDASK_PARTS; parts++) {
        CHECK(test, wholeask_kit_cut(kit, parts));
        CHECK_EQ_U64(test, longest_part(kit), longest_ms[parts]);
        CHECK(test, longest_part(kit) * 5u * parts <= sum_ms * 6u);
    }
}

static void check_itself(ctest_t *test, wholeask_kit *kit) {
    memset(&kit->cut, 0xAA, sizeof kit->cut);
    CHECK_EQ_I64(test, wholeask_split(&kit->given, 1, &kit->room, &kit->cut), WHOLEASK_CUT);
    CHECK_EQ_U64(test, kit->cut.parts, 1);
    CHECK(test, memcmp(&kit->cut.questions[0], &kit->question, sizeof kit->question) == 0);
    CHECK_EQ_U64(test, kit->cut.questions[0].targets.len, 0);
}

static void t_one_part_is_the_question_itself(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_case(eight, EIGHT);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->given.times = NULL;
    check_itself(test, kit);
    kit->question.use = BUILDASK_LOOK;
    check_itself(test, kit);
    kit->question.kind = BUILDASK_REQUIRED;
    check_itself(test, kit);
    kit->question.image.bytes[0] = 9;
    check_itself(test, kit);
}

static wholeask_kit *small(void) {
    static const wholeask_time times[] = {{5, 1}, {5, 2}, {5, 4}};
    return wholeask_kit_case(times, 3);
}

static void refuse(ctest_t *test, wholeask_kit *kit, uint32_t parts, wholeask_rc wanted) {
    memset(&kit->cut, 0xAA, sizeof kit->cut);
    memset(&g_before, 0xAA, sizeof g_before);
    CHECK_EQ_I64(test, wholeask_split(&kit->given, parts, &kit->room, &kit->cut), wanted);
    CHECK(test, memcmp(&g_before, &kit->cut, sizeof g_before) == 0);
}

static void t_what_is_no_whole_question_is_refused(ctest_t *test) {
    refuse(test, small(), 0, WHOLEASK_BAD_PARTS);
    refuse(test, small(), BUILDASK_PARTS + 1u, WHOLEASK_BAD_PARTS);
    wholeask_kit *kit = small();
    kit->question.use = BUILDASK_LOOK;
    refuse(test, kit, 2, WHOLEASK_NOT_A_WHOLE);
    kit = small();
    kit->question.kind = BUILDASK_REQUIRED;
    refuse(test, kit, 2, WHOLEASK_NOT_A_WHOLE);
    kit = small();
    kit->question.part = 2;
    kit->question.parts = 2;
    refuse(test, kit, 2, WHOLEASK_NOT_A_WHOLE);
    kit = small();
    kit->question.targets = kit->rules.required;
    refuse(test, kit, 2, WHOLEASK_NOT_A_WHOLE);
}

static void t_what_the_rules_refuse_is_not_cut(ctest_t *test) {
    wholeask_kit *kit = small();
    kit->question.image.bytes[0] = 9;
    refuse(test, kit, 2, WHOLEASK_REFUSED);
    kit = small();
    kit->question.engine.bytes[0] = 9;
    refuse(test, kit, 2, WHOLEASK_REFUSED);
    kit = small();
    kit->question.required.bytes[0] ^= 1u;
    refuse(test, kit, 2, WHOLEASK_REFUSED);
}

static void refuse_time(ctest_t *test, wholeask_time time, uint32_t modes) {
    wholeask_kit *kit = small();
    kit->question.modes = modes;
    kit->times[2] = time;
    refuse(test, kit, 2, WHOLEASK_BAD_TIMES);
}

static void t_times_that_cannot_be_are_refused(ctest_t *test) {
    wholeask_kit *kit = small();
    kit->given.count = 2;
    refuse(test, kit, 2, WHOLEASK_BAD_TIMES);
    kit = small();
    kit->given.count = 4;
    refuse(test, kit, 2, WHOLEASK_BAD_TIMES);
    refuse_time(test, (wholeask_time){5, 0}, WHOLEASK_KIT_ALL_MODES);
    refuse_time(test, (wholeask_time){5, 8}, WHOLEASK_KIT_ALL_MODES);
    refuse_time(test, (wholeask_time){5, 8}, WHOLEASK_KIT_ALL_MODES + 8u);
    refuse_time(test, (wholeask_time){5, 4}, 3);
    refuse_time(test, (wholeask_time){WHOLEASK_TIME_MOST_MS + 1u, 4}, WHOLEASK_KIT_ALL_MODES);
    kit = small();
    kit->times[2].expected_ms = WHOLEASK_TIME_MOST_MS;
    CHECK_EQ_I64(test, wholeask_split(&kit->given, 2, &kit->room, &kit->cut), WHOLEASK_CUT);
}

static void t_fewer_targets_than_parts_are_refused(ctest_t *test) {
    static const wholeask_time times[] = {{5, 1}, {5, 1}};
    refuse(test, wholeask_kit_case(times, 2), 3, WHOLEASK_TOO_FEW);
    refuse(test, wholeask_kit_case(times, 0), 2, WHOLEASK_TOO_FEW);
}

static void t_the_largest_list_fits(ctest_t *test) {
    for (uint32_t index = 0; index <= WHOLEASK_TARGETS; index++) g_times[index] = (wholeask_time){0, 1};
    wholeask_kit *kit = wholeask_kit_case(g_times, WHOLEASK_TARGETS + 1u);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    refuse(test, kit, 3, WHOLEASK_TOO_LARGE);
    CHECK(test, wholeask_kit_list(kit, WHOLEASK_TARGETS, WIDE_DIGITS));
    CHECK_EQ_U64(test, kit->rules.required.len, WHOLEASK_LIST_BYTES - 1u);
    CHECK(test, wholeask_kit_cut(kit, 3));
    CHECK(test, each_once(kit));
    CHECK(test, wholeask_kit_list(kit, WHOLEASK_TARGETS / 2u + 1u, 2u * WIDE_DIGITS + 5u));
    CHECK_EQ_U64(test, kit->rules.required.len, WHOLEASK_LIST_BYTES + 127u);
    refuse(test, kit, 3, WHOLEASK_TOO_LARGE);
}

CTEST_SUITE("wholeask_split", {"every_target_is_in_exactly_one_part", t_every_target_is_in_exactly_one_part}, {"the_cut_is_this_one", t_the_cut_is_this_one},
            {"a_part_has_no_key_until_it_is_written", t_a_part_has_no_key_until_it_is_written},
            {"the_same_question_gives_the_same_cut", t_the_same_question_gives_the_same_cut},
            {"the_longest_part_is_at_most_a_fifth_over_the_mean", t_the_longest_part_is_at_most_a_fifth_over_the_mean},
            {"one_part_is_the_question_itself", t_one_part_is_the_question_itself},
            {"what_is_no_whole_question_is_refused", t_what_is_no_whole_question_is_refused},
            {"what_the_rules_refuse_is_not_cut", t_what_the_rules_refuse_is_not_cut},
            {"times_that_cannot_be_are_refused", t_times_that_cannot_be_are_refused},
            {"fewer_targets_than_parts_are_refused", t_fewer_targets_than_parts_are_refused}, {"the_largest_list_fits", t_the_largest_list_fits})
