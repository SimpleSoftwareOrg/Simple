#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/buildask/buildask.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/buildwork/catalog/buildwork_catalog.h"

typedef struct pair {
    uint32_t here;
    uint32_t there;
    uint32_t number;
} pair;

static void expect_pairs(ctest_t *test, const pair *pairs, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, pairs[index].here, pairs[index].number);
        CHECK_EQ_U64(test, pairs[index].there, pairs[index].number);
    }
}

static void t_kinds_uses_and_modes_are_those_of_the_question(ctest_t *test) {
    static const pair pairs[] = {
        {BUILDWORK_KIND_FOLDER, BUILDASK_FOLDER, 1},       {BUILDWORK_KIND_PARENTS, BUILDASK_PARENTS, 2},
        {BUILDWORK_KIND_WHOLE, BUILDASK_WHOLE, 3},         {BUILDWORK_KIND_REQUIRED, BUILDASK_REQUIRED, 4},
        {BUILDWORK_USE_LOOK, BUILDASK_LOOK, 1},            {BUILDWORK_USE_LAND, BUILDASK_LAND, 2},
        {BUILDWORK_MODE_RELEASE, BUILDASK_RELEASE, 1},     {BUILDWORK_MODE_SANITIZER, BUILDASK_SANITIZER, 2},
        {BUILDWORK_MODE_FUZZ, BUILDASK_FUZZ, 4},           {BUILDWORK_PARTS_MOST, BUILDASK_PARTS, 3},
        {BUILDWORK_DIGEST_BYTES, BUILDASK_DIGEST_BYTES, 32}, {BUILDWORK_DIGEST_BYTES, SHA256_BYTES, 32},
    };
    expect_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

static void t_verdicts_levels_and_classes_are_those_of_the_answer(ctest_t *test) {
    static const pair pairs[] = {
        {BUILDWORK_GREEN, BUILDASK_GREEN, 1},
        {BUILDWORK_RED, BUILDASK_RED, 2},
        {BUILDWORK_NOT_PROVEN, BUILDASK_NOT_PROVEN, 3},
        {BUILDWORK_MACHINE_FAULT, BUILDASK_MACHINE_FAULT, 4},
        {BUILDWORK_LEVEL_REHEARSAL, BUILDASK_REHEARSAL, 1},
        {BUILDWORK_LEVEL_SHARED_MACHINE, BUILDASK_SHARED_MACHINE, 2},
        {BUILDWORK_LEVEL_CLEAN_MACHINE, BUILDASK_CLEAN_MACHINE, 3},
        {BUILDWORK_CLASS_QUICK, BUILDASK_QUICK, 1},
        {BUILDWORK_CLASS_JUDGE, BUILDASK_JUDGE, 2},
    };
    expect_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

static void t_reasons_are_those_of_the_judge_and_only_grow_at_the_end(ctest_t *test) {
    static const pair pairs[] = {
        {BUILDWORK_REASON_OTHER_IMAGE, BUILDASK_OTHER_IMAGE, 1},
        {BUILDWORK_REASON_OTHER_ENGINE, BUILDASK_OTHER_ENGINE, 2},
        {BUILDWORK_REASON_FEWER_TARGETS, BUILDASK_FEWER_TARGETS, 3},
        {BUILDWORK_REASON_OTHER_QUESTION, BUILDASK_OTHER_QUESTION, 4},
        {BUILDWORK_REASON_OTHER_CLASS, BUILDASK_OTHER_CLASS, 5},
        {BUILDWORK_REASON_QUICK_FOR_LANDING, BUILDASK_QUICK_FOR_LANDING, 6},
        {BUILDWORK_REASON_FOLDER_FOR_LANDING, BUILDASK_FOLDER_FOR_LANDING, 7},
        {BUILDWORK_REASON_NOTHING_TOUCHED, BUILDASK_NOTHING_TOUCHED, 8},
        {BUILDWORK_REASON_NOTHING_REQUIRED, BUILDASK_NOTHING_REQUIRED, 9},
        {BUILDWORK_REASON_NOT_COVERED, BUILDASK_NOT_COVERED, 10},
        {BUILDWORK_REASON_CHECK_MISSING, BUILDASK_CHECK_MISSING, 11},
        {BUILDWORK_REASON_NOT_CLAIMED, BUILDASK_NOT_CLAIMED, 12},
        {BUILDWORK_REASON_NOT_FRESH, BUILDASK_NOT_FRESH, 13},
        {BUILDWORK_REASON_NOT_FRESH + 1, BUILDASK_REASONS, 14},
    };
    expect_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

CTEST_SUITE("buildwork_codes",
            {"kinds_uses_and_modes_are_those_of_the_question", t_kinds_uses_and_modes_are_those_of_the_question},
            {"verdicts_levels_and_classes_are_those_of_the_answer", t_verdicts_levels_and_classes_are_those_of_the_answer},
            {"reasons_are_those_of_the_judge_and_only_grow_at_the_end", t_reasons_are_those_of_the_judge_and_only_grow_at_the_end})
