#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/hooks/hooks.h"

static void hooks_counters_test_expect(ctest_t *test, const hooks_counters_t *counters, hooks_result_t result) {
    hooks_counters_t expected = {0};
    if (result == HOOKS_RESULT_BAD_REQUEST) expected.bad_request = 1;
    if (result == HOOKS_RESULT_NOT_FOUND) expected.not_found = 1;
    if (result == HOOKS_RESULT_TOO_LARGE) expected.too_large = 1;
    if (result == HOOKS_RESULT_FORBIDDEN) expected.forbidden = 1;
    if (result == HOOKS_RESULT_INTERNAL) expected.internal = 1;
    if (result == HOOKS_RESULT_ACCEPTED) expected.accepted = 1;
    if (result == HOOKS_RESULT_HANDSHAKE) expected.handshake = 1;
    CHECK_EQ_U64(test, counters->bad_request, expected.bad_request);
    CHECK_EQ_U64(test, counters->not_found, expected.not_found);
    CHECK_EQ_U64(test, counters->too_large, expected.too_large);
    CHECK_EQ_U64(test, counters->forbidden, expected.forbidden);
    CHECK_EQ_U64(test, counters->internal, expected.internal);
    CHECK_EQ_U64(test, counters->accepted, expected.accepted);
    CHECK_EQ_U64(test, counters->handshake, expected.handshake);
}

static void hooks_counters_test_each_result_has_its_counter(ctest_t *test) {
    hooks_counters_t counters = {0};
    hooks_counters_note(&counters, HOOKS_RESULT_BAD_REQUEST);
    hooks_counters_test_expect(test, &counters, HOOKS_RESULT_BAD_REQUEST);
    counters = (hooks_counters_t){0};
    hooks_counters_note(&counters, HOOKS_RESULT_NOT_FOUND);
    hooks_counters_test_expect(test, &counters, HOOKS_RESULT_NOT_FOUND);
    counters = (hooks_counters_t){0};
    hooks_counters_note(&counters, HOOKS_RESULT_TOO_LARGE);
    hooks_counters_test_expect(test, &counters, HOOKS_RESULT_TOO_LARGE);
    counters = (hooks_counters_t){0};
    hooks_counters_note(&counters, HOOKS_RESULT_FORBIDDEN);
    hooks_counters_test_expect(test, &counters, HOOKS_RESULT_FORBIDDEN);
    counters = (hooks_counters_t){0};
    hooks_counters_note(&counters, HOOKS_RESULT_INTERNAL);
    hooks_counters_test_expect(test, &counters, HOOKS_RESULT_INTERNAL);
    counters = (hooks_counters_t){0};
    hooks_counters_note(&counters, HOOKS_RESULT_ACCEPTED);
    hooks_counters_test_expect(test, &counters, HOOKS_RESULT_ACCEPTED);
    counters = (hooks_counters_t){0};
    hooks_counters_note(&counters, HOOKS_RESULT_HANDSHAKE);
    hooks_counters_test_expect(test, &counters, HOOKS_RESULT_HANDSHAKE);
}

static void hooks_counters_test_counts_accumulate_and_saturate(ctest_t *test) {
    hooks_counters_t counters = {0};
    hooks_counters_note(&counters, HOOKS_RESULT_FORBIDDEN);
    hooks_counters_note(&counters, HOOKS_RESULT_FORBIDDEN);
    hooks_counters_note(&counters, HOOKS_RESULT_ACCEPTED);
    CHECK_EQ_U64(test, counters.forbidden, 2);
    CHECK_EQ_U64(test, counters.accepted, 1);
    CHECK_EQ_U64(test, counters.handshake, 0);
    counters.forbidden = UINT64_MAX;
    hooks_counters_note(&counters, HOOKS_RESULT_FORBIDDEN);
    CHECK_EQ_U64(test, counters.forbidden, UINT64_MAX);
    counters.accepted = UINT64_MAX;
    hooks_counters_note(&counters, HOOKS_RESULT_ACCEPTED);
    CHECK_EQ_U64(test, counters.accepted, UINT64_MAX);
}

static void hooks_counters_test_null_counters_is_ignored(ctest_t *test) {
    hooks_counters_note(NULL, HOOKS_RESULT_ACCEPTED);
    hooks_counters_t counters = {0};
    hooks_counters_note(&counters, HOOKS_RESULT_HANDSHAKE);
    CHECK_EQ_U64(test, counters.handshake, 1);
}

CTEST_SUITE("hooks_counters",
    {"each_result_has_its_counter", hooks_counters_test_each_result_has_its_counter},
    {"counts_accumulate_and_saturate", hooks_counters_test_counts_accumulate_and_saturate},
    {"null_counters_is_ignored", hooks_counters_test_null_counters_is_ignored})
