#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static const char ADVICE_TRIPLE_ACTS[] = "VdUqFmRHPwea";

static void advice_triples_log(ctest_t *test, const advice_context *context,
                               uint8_t kind, const char *detail) {
    (void)test;
    (void)fprintf(stderr, "TRIPLE[%u] hist='%s' delay=%u tool=%u: %.220s\n",
                  (unsigned)kind, context->history, (unsigned)context->delay_s,
                  (unsigned)context->tool, detail);
}

static void advice_triples_run(ctest_t *test, const char *start, size_t first_idx, size_t second_idx) {
    char history[16];
    advice_stats_reset();
    advice_set_known_table(NULL, 0u);
    advice_set_reporter(advice_triples_log);
    for (size_t third = 0u; ADVICE_TRIPLE_ACTS[third] != '\0'; third++) {
        (void)snprintf(history, sizeof history, "%s%c%c%c", start,
                       ADVICE_TRIPLE_ACTS[first_idx], ADVICE_TRIPLE_ACTS[second_idx],
                       ADVICE_TRIPLE_ACTS[third]);
        advice_check_history(test, history, 0u, ADVICE_SETUP_PLAIN);
        advice_check_history(test, history, 5u, ADVICE_SETUP_PLAIN);
    }
    CHECK(test, advice_stats_get()->histories >= 1u);
    advice_set_reporter(NULL);
}

static void t_advice_triples_hand_one(ctest_t *test) { advice_triples_run(test, "h", 0u, 0u); }
static void t_advice_triples_hand_two(ctest_t *test) { advice_triples_run(test, "h", 3u, 0u); }
static void t_advice_triples_hand_three(ctest_t *test) { advice_triples_run(test, "h", 6u, 7u); }
static void t_advice_triples_hand_four(ctest_t *test) { advice_triples_run(test, "h", 9u, 10u); }
static void t_advice_triples_later_one(ctest_t *test) { advice_triples_run(test, "Z", 0u, 0u); }
static void t_advice_triples_later_two(ctest_t *test) { advice_triples_run(test, "Z", 0u, 3u); }
static void t_advice_triples_later_three(ctest_t *test) { advice_triples_run(test, "Z", 6u, 7u); }
static void t_advice_triples_later_four(ctest_t *test) { advice_triples_run(test, "Z", 9u, 10u); }

CTEST_SUITE("posting_advice_triples",
            {"hand_one", t_advice_triples_hand_one},
            {"hand_two", t_advice_triples_hand_two},
            {"hand_three", t_advice_triples_hand_three},
            {"hand_four", t_advice_triples_hand_four},
            {"later_one", t_advice_triples_later_one},
            {"later_two", t_advice_triples_later_two},
            {"later_three", t_advice_triples_later_three},
            {"later_four", t_advice_triples_later_four})
