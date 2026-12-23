#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/clone/clone.h"

static const char *const refused_sizes[] = {"12345678901234567890\t.\n", "\t.\n", "12", "12 \t.", ""};

static void t_a_hash_is_forty_lower_hex(ctest_t *test) {
    CHECK(test, clone_hex_ok("0123456789abcdef0123456789abcdef01234567", 40u));
    CHECK(test, !clone_hex_ok("0123456789ABCDEF0123456789abcdef01234567", 40u));
    CHECK(test, !clone_hex_ok("0123456789abcdef0123456789abcdef0123456g", 40u));
    CHECK(test, !clone_hex_ok("0123456789abcdef0123456789abcdef0123456", 39u));
    CHECK(test, !clone_hex_ok("0123456789abcdef0123456789abcdef012345678", 41u));
    CHECK(test, !clone_hex_ok(NULL, 40u));
}

static bool size_is(const char *text, uint64_t want) {
    uint64_t size = 0;
    return clone_size_of((const unsigned char *)text, strlen(text), &size) && size == want;
}

static bool size_refused(const char *text) {
    uint64_t size = 7u;
    return !clone_size_of((const unsigned char *)text, strlen(text), &size) && size == 7u;
}

static void t_the_size_is_the_first_number(ctest_t *test) {
    uint64_t size = 0;
    CHECK(test, size_is("1048576\t.\n", 1048576u));
    CHECK(test, size_is("0\t.", 0u));
    CHECK(test, size_is("1234567890123456789\t.\n", 1234567890123456789u));
    for (size_t index = 0; index < sizeof refused_sizes / sizeof refused_sizes[0]; index++) {
        CHECK(test, size_refused(refused_sizes[index]));
    }
    CHECK(test, !clone_size_of(NULL, 0u, &size));
    CHECK(test, !clone_size_of((const unsigned char *)"1\t", 2u, NULL));
}

static void t_a_step_id_carries_the_run_and_the_step(ctest_t *test) {
    uint64_t first = clone_step_id(1000u, CLONE_STEP_COPY);
    uint64_t last = clone_step_id(1000u, CLONE_STEP_GATE);
    CHECK_EQ_U64(test, first, 4683743612465316840u);
    CHECK_EQ_U64(test, last, 5116089176692884456u);
    CHECK(test, clone_is_step(first));
    CHECK_EQ_U64(test, clone_step_of(first), CLONE_STEP_COPY);
    CHECK_EQ_U64(test, clone_step_of(last), CLONE_STEP_GATE);
    CHECK_EQ_U64(test, clone_target_of(last), 1000u);
    CHECK(test, !clone_is_step(1000u));
    CHECK(test, !clone_is_step(1000u | ((uint64_t)1 << 63)));
    CHECK(test, !clone_is_step((uint64_t)1 << 62));
    CHECK(test, !clone_is_step(((uint64_t)1 << 62) | ((uint64_t)8 << 56) | 1000u));
    CHECK_EQ_U64(test, clone_step_of(1000u), CLONE_STEPS);
    CHECK_EQ_U64(test, clone_target_of(1000u), 0u);
    CHECK_EQ_U64(test, clone_step_id(0u, CLONE_STEP_COPY), 0u);
    CHECK_EQ_U64(test, clone_step_id(1000u, CLONE_STEPS), 0u);
    CHECK_EQ_U64(test, clone_step_id(72057594037927936u, CLONE_STEP_COPY), 0u);
    CHECK(test, clone_run_id_ok(72057594037927935u));
    CHECK(test, !clone_run_id_ok(72057594037927936u));
}

static void t_follow_step_ids_use_fields_43_and_44(ctest_t *test) {
    uint64_t apply = clone_step_id(1000u, CLONE_STEP_APPLY);
    uint64_t diff = clone_step_id(1000u, CLONE_STEP_DIFF);
    CHECK_EQ_U64(test, (apply >> CLONE_STEP_SHIFT) & CLONE_STEP_FIELD, CLONE_FOLLOW_FIRST_FIELD);
    CHECK_EQ_U64(test, (diff >> CLONE_STEP_SHIFT) & CLONE_STEP_FIELD, CLONE_FOLLOW_LAST_FIELD);
    CHECK(test, clone_is_step(apply) && clone_is_step(diff));
    CHECK_EQ_U64(test, clone_step_of(apply), CLONE_STEP_APPLY);
    CHECK_EQ_U64(test, clone_step_of(diff), CLONE_STEP_DIFF);
    CHECK_EQ_U64(test, clone_target_of(apply), 1000u);
    CHECK_EQ_U64(test, clone_target_of(diff), 1000u);
    CHECK(test, !clone_is_step(((uint64_t)1 << CLONE_MARK_SHIFT) | ((uint64_t)42 << CLONE_STEP_SHIFT) | 1000u));
    CHECK(test, !clone_is_step(((uint64_t)1 << CLONE_MARK_SHIFT) | ((uint64_t)45 << CLONE_STEP_SHIFT) | 1000u));
}

static void t_the_programs_and_the_head(ctest_t *test) {
    CHECK_EQ_STR(test, clone_programs[CLONE_STEP_COPY], "git-clone");
    CHECK_EQ_STR(test, clone_programs[CLONE_STEP_SPARSE], "git-sparse");
    CHECK_EQ_STR(test, clone_programs[CLONE_STEP_SWITCH], "git-switch");
    CHECK_EQ_STR(test, clone_programs[CLONE_STEP_UNREMOTE], "git-unremote");
    CHECK_EQ_STR(test, clone_programs[CLONE_STEP_BASE], "git-base");
    CHECK_EQ_STR(test, clone_programs[CLONE_STEP_SIZE], "du-size");
    CHECK_EQ_STR(test, clone_programs[CLONE_STEP_GATE], "git-gate");
    CHECK_EQ_STR(test, clone_programs[CLONE_STEP_APPLY], "git-follow");
    CHECK_EQ_STR(test, clone_programs[CLONE_STEP_DIFF], "git-follow-diff");
    CHECK_EQ_STR(test, clone_head, "HEAD");
}

CTEST_SUITE("clone_check",
            {"a_hash_is_forty_lower_hex", t_a_hash_is_forty_lower_hex},
            {"the_size_is_the_first_number", t_the_size_is_the_first_number},
            {"a_step_id_carries_the_run_and_the_step", t_a_step_id_carries_the_run_and_the_step},
            {"follow_step_ids_use_fields_43_and_44", t_follow_step_ids_use_fields_43_and_44},
            {"the_programs_and_the_head", t_the_programs_and_the_head})
