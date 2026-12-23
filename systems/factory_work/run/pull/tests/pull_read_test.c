#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/pull/pull.h"

typedef struct pull_case {
    const char *text;
    uint8_t state;
    uint16_t total;
    uint16_t passed;
    uint16_t failed;
    uint16_t pending;
} pull_case;

static const pull_case accepted[] = {
    {"OPEN 5 3 2\n", PULL_OPEN, 5u, 3u, 0u, 2u},
    {"OPEN 4 4 0\n", PULL_OPEN, 4u, 4u, 0u, 0u},
    {"OPEN 5 4 0\n", PULL_OPEN, 5u, 4u, 1u, 0u},
    {"MERGED 5 5 0\n", PULL_MERGED, 5u, 5u, 0u, 0u},
    {"CLOSED 3 2 1\n", PULL_CLOSED, 3u, 2u, 0u, 1u},
    {"OPEN 0 0 0", PULL_OPEN, 0u, 0u, 0u, 0u}
};

static const char *const refused[] = {
    "", "OPEN 1 1 0\nOPEN 1 1 0\n", "OPEN  1 1 0", "OPEN\t1 1 0", "open 1 1 0", "OPEN 01 1 1",
    "OPEN 10000 1 1", "OPEN 3 2 2", "OPEN 1 2", "OPEN 1 1 0 x\n", "OPEN 1 1 0\n\n", "OPEN 1 1 0\r\n"
};

static const char *const odd_merges[] = {
    "OPEN 1 1 0 ", "OPEN 1 1 0 mergeable", "OPEN 1 1 0  MERGEABLE", "OPEN 1 1 0 MERGEABLE ", "OPEN 1 1 0 MERGEABLES",
    "OPEN 1 1 0 CONFLICT", "OPEN 1 1 0MERGEABLE", "OPEN 1 1 MERGEABLE", "OPEN 1 1 0 UNKNOWN 1", "MERGEABLE"
};

static uint8_t merge_of(const char *text) {
    pull_state state;
    if (!pull_read((const unsigned char *)text, strlen(text), &state) || state.total != 14u) return UINT8_MAX;
    return state.merge;
}

static bool zero_state(const pull_state *state) {
    static const pull_state zero;
    return memcmp(state, &zero, sizeof zero) == 0;
}

static void t_read_accepts_whole_lines(ctest_t *test) {
    for (size_t index = 0; index < sizeof accepted / sizeof accepted[0]; index++) {
        pull_state state;
        const pull_case *item = &accepted[index];
        CHECK(test, pull_read((const unsigned char *)item->text, strlen(item->text), &state));
        CHECK_EQ_U64(test, state.state, item->state);
        CHECK_EQ_U64(test, state.total, item->total);
        CHECK_EQ_U64(test, state.passed, item->passed);
        CHECK_EQ_U64(test, state.failed, item->failed);
        CHECK_EQ_U64(test, state.pending, item->pending);
    }
}

static void t_read_refuses_anything_else(ctest_t *test) {
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        pull_state state;
        memset(&state, 0x5a, sizeof state);
        CHECK(test, !pull_read((const unsigned char *)refused[index], strlen(refused[index]), &state));
        CHECK(test, zero_state(&state));
    }
    pull_state state;
    memset(&state, 0x5a, sizeof state);
    CHECK(test, !pull_read(NULL, 3u, &state));
    CHECK(test, zero_state(&state));
    CHECK(test, !pull_read((const unsigned char *)"OPEN 1 1 0", 10u, NULL));
}

static void t_the_merge_word_is_read(ctest_t *test) {
    CHECK_EQ_U64(test, merge_of("OPEN 14 14 0\n"), PULL_MERGE_UNTOLD);
    CHECK_EQ_U64(test, merge_of("OPEN 14 14 0 MERGEABLE\n"), PULL_MERGE_CLEAR);
    CHECK_EQ_U64(test, merge_of("OPEN 14 14 0 CONFLICTING\n"), PULL_MERGE_CONFLICT);
    CHECK_EQ_U64(test, merge_of("MERGED 14 14 0 UNKNOWN"), PULL_MERGE_UNKNOWN);
    for (size_t index = 0; index < sizeof odd_merges / sizeof odd_merges[0]; index++) {
        pull_state state;
        CHECK(test, !pull_read((const unsigned char *)odd_merges[index], strlen(odd_merges[index]), &state));
        CHECK(test, zero_state(&state));
    }
}

static void t_a_cancelled_check_counts_as_failed(ctest_t *test) {
    static const char running[] = "OPEN 4 2 1 MERGEABLE\n";
    static const char settled[] = "OPEN 4 3 0 MERGEABLE\n";
    static const char alone[] = "OPEN 2 0 0 MERGEABLE\n";
    pull_state state;
    CHECK(test, pull_read((const unsigned char *)running, sizeof running - 1u, &state));
    CHECK_EQ_U64(test, state.failed, 1u);
    CHECK_EQ_U64(test, state.pending, 1u);
    CHECK(test, pull_read((const unsigned char *)settled, sizeof settled - 1u, &state));
    CHECK_EQ_U64(test, state.failed, 1u);
    CHECK_EQ_U64(test, state.pending, 0u);
    CHECK(test, pull_read((const unsigned char *)alone, sizeof alone - 1u, &state));
    CHECK_EQ_U64(test, state.failed, 2u);
    CHECK_EQ_U64(test, state.passed, 0u);
}

static void t_same_compares_every_count(ctest_t *test) {
    pull_state one = {.total = 5u, .passed = 3u, .failed = 0u, .pending = 2u, .state = PULL_OPEN};
    pull_state two = one;
    CHECK(test, pull_same(&one, &two));
    CHECK(test, !pull_same(&one, NULL));
    CHECK(test, !pull_same(NULL, &two));
    two.pending = 1u;
    CHECK(test, !pull_same(&one, &two));
    two = one;
    two.passed = 2u;
    CHECK(test, !pull_same(&one, &two));
    two = one;
    two.failed = 1u;
    CHECK(test, !pull_same(&one, &two));
    two = one;
    two.total = 6u;
    CHECK(test, !pull_same(&one, &two));
    two = one;
    two.state = PULL_CLOSED;
    CHECK(test, !pull_same(&one, &two));
}

CTEST_SUITE("pull_read",
            {"read_accepts_whole_lines", t_read_accepts_whole_lines},
            {"a_cancelled_check_counts_as_failed", t_a_cancelled_check_counts_as_failed},
            {"read_refuses_anything_else", t_read_refuses_anything_else},
            {"the_merge_word_is_read", t_the_merge_word_is_read},
            {"same_compares_every_count", t_same_compares_every_count})
