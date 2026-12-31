#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/src/cred_index.h"
#include "lib/fmt/cred/tests/credidx.h"

enum {
    VALUES = 32,
    FORM_BYTES = CRED_PATH_MAX + CRED_AUTHORIZATION_MAX + CRED_BODY_MAX,
    TEXT_BYTES = 1048576,
    BUILD_BOUND = 6000000,
    LOOKUP_BOUND = 18,
    ESCAPE_EVERY = 61
};

static const char g_alphabet[] = "GHIJKLMNOPQRSTUVWXYZghijklmnopqrstuvwxyz!#$%&()*+,-./:;<=>?@[]^_`{|}~";

static cred_index g_index;
static char g_values[VALUES][CRED_VALUE_MAX];
static char g_forms[FORM_BYTES];
static char g_text[TEXT_BYTES];

static void random_bytes(uint64_t *state, char *into, size_t length) {
    size_t letters = sizeof g_alphabet - 1;
    for (size_t index = 0; index < length; index++) {
        into[index] = g_alphabet[credidx_next(state) % letters];
    }
}

static uint64_t build_at_the_caps(void) {
    uint64_t state = 0x538A;
    uint64_t compared = 0;
    memset(&g_index, 0, sizeof g_index);
    random_bytes(&state, &g_values[0][0], sizeof g_values);
    random_bytes(&state, g_forms, sizeof g_forms);
    for (size_t value = 0; value < VALUES; value++) {
        cred_index_add(&g_index, (core_str_t){g_values[value], CRED_VALUE_MAX});
    }
    cred_index_add(&g_index, (core_str_t){g_forms, CRED_PATH_MAX});
    cred_index_add(&g_index, (core_str_t){g_forms + CRED_PATH_MAX, CRED_AUTHORIZATION_MAX});
    cred_index_add(&g_index, (core_str_t){g_forms + CRED_PATH_MAX + CRED_AUTHORIZATION_MAX, CRED_BODY_MAX});
    cred_index_order(&g_index, &compared);
    g_index.state = CRED_INDEX_SEALED;
    return compared;
}

static void t_index_build_at_the_caps_stays_below_six_million_comparisons(ctest_t *test) {
    uint64_t compared = build_at_the_caps();
    fprintf(stderr, "build: %u windows kept, %llu key comparisons\n", (unsigned)g_index.mixed,
            (unsigned long long)compared);
    CHECK(test, compared < BUILD_BOUND);
    CHECK(test, g_index.mixed > VALUES * (CRED_VALUE_MAX - 7) && g_index.digits == 0);
    CHECK(test, !credidx_finds(&g_index, "no echo here"));
    CHECK(test, cred_index_finds(&g_index, (core_str_t){g_values[7] + 100, CRED_ECHO_MIN}));
    CHECK(test, cred_index_finds(&g_index, (core_str_t){g_forms + FORM_BYTES - CRED_ECHO_MIN, CRED_ECHO_MIN}));
}

static void t_index_build_of_a_full_index_stays_below_six_million_comparisons(ctest_t *test) {
    uint64_t state = 0x538B;
    uint64_t compared = 0;
    memset(&g_index, 0, sizeof g_index);
    random_bytes(&state, g_text, CRED_INDEX_WINDOWS + 7);
    cred_index_add(&g_index, (core_str_t){g_text, CRED_INDEX_WINDOWS + 7});
    CHECK_EQ_U64(test, g_index.mixed, CRED_INDEX_WINDOWS);
    cred_index_order(&g_index, &compared);
    fprintf(stderr, "full build: %llu key comparisons\n", (unsigned long long)compared);
    CHECK(test, compared < BUILD_BOUND);
}

static void escaped_text(uint64_t *state) {
    static const char *const escapes[] = {"\\n", "\\u00e9", "\\ud83d\\ude00", "\\\"", "\\/", "\\u0047"};
    random_bytes(state, g_text, TEXT_BYTES);
    for (size_t position = 0; position + 16 < TEXT_BYTES; position += ESCAPE_EVERY) {
        const char *escape = escapes[credidx_next(state) % 6];
        memcpy(g_text + position, escape, strlen(escape));
    }
}

static void t_index_search_costs_at_most_36_comparisons_per_stored_byte(ctest_t *test) {
    uint64_t state = 0x538C;
    bool found = true;
    uint64_t compared = 0;
    (void)build_at_the_caps();
    escaped_text(&state);
    cred_index_search(&g_index, (core_str_t){g_text, TEXT_BYTES}, &found, &compared);
    fprintf(stderr, "search with escapes: %llu key comparisons for %u bytes\n", (unsigned long long)compared,
            (unsigned)TEXT_BYTES);
    CHECK(test, !found);
    CHECK(test, compared <= 2u * LOOKUP_BOUND * (uint64_t)TEXT_BYTES);
    CHECK(test, compared > (uint64_t)LOOKUP_BOUND * TEXT_BYTES);
}

static void t_index_search_without_a_backslash_reads_one_stream(ctest_t *test) {
    uint64_t state = 0x538D;
    bool found = true;
    uint64_t compared = 0;
    (void)build_at_the_caps();
    random_bytes(&state, g_text, TEXT_BYTES);
    cred_index_search(&g_index, (core_str_t){g_text, TEXT_BYTES}, &found, &compared);
    fprintf(stderr, "search without escapes: %llu key comparisons for %u bytes\n", (unsigned long long)compared,
            (unsigned)TEXT_BYTES);
    CHECK(test, !found);
    CHECK(test, compared <= (uint64_t)LOOKUP_BOUND * TEXT_BYTES);
    CHECK(test, compared > (uint64_t)(LOOKUP_BOUND - 2) * (TEXT_BYTES - 7));
    cred_index_wipe(&g_index);
    CHECK(test, credidx_all_zero(&g_index, sizeof g_index));
}

CTEST_SUITE("cred_index_cost",
            {"index_build_at_the_caps_stays_below_six_million_comparisons",
             t_index_build_at_the_caps_stays_below_six_million_comparisons},
            {"index_build_of_a_full_index_stays_below_six_million_comparisons",
             t_index_build_of_a_full_index_stays_below_six_million_comparisons},
            {"index_search_costs_at_most_36_comparisons_per_stored_byte",
             t_index_search_costs_at_most_36_comparisons_per_stored_byte},
            {"index_search_without_a_backslash_reads_one_stream", t_index_search_without_a_backslash_reads_one_stream})
