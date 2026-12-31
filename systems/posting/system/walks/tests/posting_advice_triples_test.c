#include <stdio.h>
#include <string.h>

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

static const advice_report_ops advice_triples_log_ops = {.report = advice_triples_log};

typedef struct advice_triple_spec {
    const char *start;
    const char *case_name;
    size_t first_idx;
    size_t second_idx;
} advice_triple_spec;

static void advice_triples_run(ctest_t *test, const advice_triple_spec *spec) {
    char history[16];
    advice_stats_reset();
    advice_set_reporter(&advice_triples_log_ops);
    for (size_t third = 0u; ADVICE_TRIPLE_ACTS[third] != '\0'; third++) {
        (void)snprintf(history, sizeof history, "%s%c%c%c", spec->start,
                       ADVICE_TRIPLE_ACTS[spec->first_idx], ADVICE_TRIPLE_ACTS[spec->second_idx],
                       ADVICE_TRIPLE_ACTS[third]);
        advice_check_history(test, history, 0u, ADVICE_SETUP_PLAIN);
        advice_check_history(test, history, 5u, ADVICE_SETUP_PLAIN);
    }
    CHECK(test, advice_stats_get()->histories >= 1u);
    advice_set_reporter(NULL);
    advice_case_done(test, ADVICE_PROGRAM_TRIPLES, spec->case_name);
}

static void t_advice_triples_hand_one(ctest_t *test) {
    static const advice_triple_spec spec = {.start = "h", .case_name = "hand_one", .first_idx = 0u, .second_idx = 0u};
    advice_triples_run(test, &spec);
}
static void t_advice_triples_hand_two(ctest_t *test) {
    static const advice_triple_spec spec = {.start = "h", .case_name = "hand_two", .first_idx = 3u, .second_idx = 0u};
    advice_triples_run(test, &spec);
}
static void t_advice_triples_hand_three(ctest_t *test) {
    static const advice_triple_spec spec = {.start = "h", .case_name = "hand_three", .first_idx = 6u, .second_idx = 7u};
    advice_triples_run(test, &spec);
}
static void t_advice_triples_hand_four(ctest_t *test) {
    static const advice_triple_spec spec = {.start = "h", .case_name = "hand_four", .first_idx = 9u, .second_idx = 10u};
    advice_triples_run(test, &spec);
}
static void t_advice_triples_later_one(ctest_t *test) {
    static const advice_triple_spec spec = {.start = "Z", .case_name = "later_one", .first_idx = 0u, .second_idx = 0u};
    advice_triples_run(test, &spec);
}
static void t_advice_triples_later_two(ctest_t *test) {
    static const advice_triple_spec spec = {.start = "Z", .case_name = "later_two", .first_idx = 0u, .second_idx = 3u};
    advice_triples_run(test, &spec);
}
static void t_advice_triples_later_three(ctest_t *test) {
    static const advice_triple_spec spec = {.start = "Z", .case_name = "later_three", .first_idx = 6u, .second_idx = 7u};
    advice_triples_run(test, &spec);
}
static void t_advice_triples_later_four(ctest_t *test) {
    static const advice_triple_spec spec = {.start = "Z", .case_name = "later_four", .first_idx = 9u, .second_idx = 10u};
    advice_triples_run(test, &spec);
}

static void t_advice_long_input_stays_bounded(ctest_t *test) {
    static char sentence[ADVICE_MAX_SENTENCE];
    static char way[ADVICE_MAX_WAY];
    static advice_way parsed;
    static advice_way ways[ADVICE_MAX_WAYS];
    size_t count = 0u;
    const char *piece = "call approve ";
    size_t piece_len = strlen(piece);
    for (size_t index = 0u; index + piece_len < sizeof way; index += piece_len) {
        memcpy(way + index, piece, piece_len);
    }
    way[sizeof way - 1u] = '\0';
    CHECK(test, advice_parse_way(way, "", &parsed));
    CHECK_EQ_U64(test, parsed.count, 10u);
    const char *split = "call approve; or ";
    size_t split_len = strlen(split);
    for (size_t index = 0u; index + split_len < sizeof sentence; index += split_len) {
        memcpy(sentence + index, split, split_len);
    }
    sentence[sizeof sentence - 1u] = '\0';
    CHECK(test, advice_split_ways(sentence, ways, &count));
    CHECK_EQ_U64(test, count, 10u);
    advice_case_done(test, ADVICE_PROGRAM_TRIPLES, "long_input_stays_bounded");
}

CTEST_SUITE("posting_advice_triples",
            {"hand_one", t_advice_triples_hand_one},
            {"hand_two", t_advice_triples_hand_two},
            {"hand_three", t_advice_triples_hand_three},
            {"hand_four", t_advice_triples_hand_four},
            {"later_one", t_advice_triples_later_one},
            {"later_two", t_advice_triples_later_two},
            {"later_three", t_advice_triples_later_three},
            {"later_four", t_advice_triples_later_four},
            {"long_input_stays_bounded", t_advice_long_input_stays_bounded})
