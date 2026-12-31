#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static const char ADVICE_FULL_PAIR_ACTS[] = "VdUqFmRHPwea~<s^";

typedef struct advice_full_spec {
    const char *start;
    const char *case_name;
    size_t first_idx;
    size_t count;
    bool expect_played;
    uint8_t reserved[7];
} advice_full_spec;

static void advice_full_pairs_log(ctest_t *test, const advice_context *context,
                                  uint8_t kind, const char *detail) {
    (void)test;
    (void)fprintf(stderr, "PAIR[%u] hist='%s' delay=%u tool=%u: %.220s\n",
                  (unsigned)kind, context->history, (unsigned)context->delay_s,
                  (unsigned)context->tool, detail);
}

static const advice_report_ops advice_full_pairs_log_ops = {.report = advice_full_pairs_log};

static void advice_full_slice(ctest_t *test, const advice_full_spec *spec) {
    char history[16];
    size_t stop = spec->first_idx + spec->count;
    advice_stats_reset();
    advice_set_reporter(&advice_full_pairs_log_ops);
    for (size_t first = spec->first_idx; first < stop && ADVICE_FULL_PAIR_ACTS[first] != '\0'; first++) {
        for (size_t second = 0u; ADVICE_FULL_PAIR_ACTS[second] != '\0'; second++) {
            (void)snprintf(history, sizeof history, "%s%c%c", spec->start,
                           ADVICE_FULL_PAIR_ACTS[first], ADVICE_FULL_PAIR_ACTS[second]);
            advice_check_history(test, history, 0u, ADVICE_SETUP_PLAIN);
        }
    }
    if (spec->expect_played) {
        CHECK(test, advice_stats_get()->histories >= 1u);
    } else {
        CHECK_EQ_U64(test, advice_stats_get()->histories, 0u);
    }
    advice_set_reporter(NULL);
    advice_case_done(test, ADVICE_PROGRAM_FULL_PAIRS, spec->case_name);
}

static void t_advice_full_h_0(ctest_t *test) {
    static const advice_full_spec spec = {.start = "h", .case_name = "full_h_0", .first_idx = 0u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_h_1(ctest_t *test) {
    static const advice_full_spec spec = {.start = "h", .case_name = "full_h_1", .first_idx = 2u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_h_2(ctest_t *test) {
    static const advice_full_spec spec = {.start = "h", .case_name = "full_h_2", .first_idx = 4u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_h_3(ctest_t *test) {
    static const advice_full_spec spec = {.start = "h", .case_name = "full_h_3", .first_idx = 6u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_h_4(ctest_t *test) {
    static const advice_full_spec spec = {.start = "h", .case_name = "full_h_4", .first_idx = 8u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_h_5(ctest_t *test) {
    static const advice_full_spec spec = {.start = "h", .case_name = "full_h_5", .first_idx = 10u, .count = 2u, .expect_played = false};
    advice_full_slice(test, &spec);
}
static void t_advice_full_h_6(ctest_t *test) {
    static const advice_full_spec spec = {.start = "h", .case_name = "full_h_6", .first_idx = 12u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_h_7(ctest_t *test) {
    static const advice_full_spec spec = {.start = "h", .case_name = "full_h_7", .first_idx = 14u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}

static void t_advice_full_z_0(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Z", .case_name = "full_z_0", .first_idx = 0u, .count = 1u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_z_0_last(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Z", .case_name = "full_z_0_last", .first_idx = 1u, .count = 1u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_z_1(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Z", .case_name = "full_z_1", .first_idx = 2u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_z_2(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Z", .case_name = "full_z_2", .first_idx = 4u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_z_3(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Z", .case_name = "full_z_3", .first_idx = 6u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_z_4(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Z", .case_name = "full_z_4", .first_idx = 8u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_z_5(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Z", .case_name = "full_z_5", .first_idx = 10u, .count = 2u, .expect_played = false};
    advice_full_slice(test, &spec);
}
static void t_advice_full_z_6(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Z", .case_name = "full_z_6", .first_idx = 12u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_z_7(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Z", .case_name = "full_z_7", .first_idx = 14u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}

static void t_advice_full_q_0(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Q", .case_name = "full_q_0", .first_idx = 0u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_q_1(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Q", .case_name = "full_q_1", .first_idx = 2u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_q_2(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Q", .case_name = "full_q_2", .first_idx = 4u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_q_3(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Q", .case_name = "full_q_3", .first_idx = 6u, .count = 2u, .expect_played = false};
    advice_full_slice(test, &spec);
}
static void t_advice_full_q_4(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Q", .case_name = "full_q_4", .first_idx = 8u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_q_5(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Q", .case_name = "full_q_5", .first_idx = 10u, .count = 2u, .expect_played = false};
    advice_full_slice(test, &spec);
}
static void t_advice_full_q_6(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Q", .case_name = "full_q_6", .first_idx = 12u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}
static void t_advice_full_q_7(ctest_t *test) {
    static const advice_full_spec spec = {.start = "Q", .case_name = "full_q_7", .first_idx = 14u, .count = 2u, .expect_played = true};
    advice_full_slice(test, &spec);
}

CTEST_SUITE("posting_advice_full_pairs",
            {"full_h_0", t_advice_full_h_0},
            {"full_h_1", t_advice_full_h_1},
            {"full_h_2", t_advice_full_h_2},
            {"full_h_3", t_advice_full_h_3},
            {"full_h_4", t_advice_full_h_4},
            {"full_h_5", t_advice_full_h_5},
            {"full_h_6", t_advice_full_h_6},
            {"full_h_7", t_advice_full_h_7},
            {"full_z_0", t_advice_full_z_0},
            {"full_z_0_last", t_advice_full_z_0_last},
            {"full_z_1", t_advice_full_z_1},
            {"full_z_2", t_advice_full_z_2},
            {"full_z_3", t_advice_full_z_3},
            {"full_z_4", t_advice_full_z_4},
            {"full_z_5", t_advice_full_z_5},
            {"full_z_6", t_advice_full_z_6},
            {"full_z_7", t_advice_full_z_7},
            {"full_q_0", t_advice_full_q_0},
            {"full_q_1", t_advice_full_q_1},
            {"full_q_2", t_advice_full_q_2},
            {"full_q_3", t_advice_full_q_3},
            {"full_q_4", t_advice_full_q_4},
            {"full_q_5", t_advice_full_q_5},
            {"full_q_6", t_advice_full_q_6},
            {"full_q_7", t_advice_full_q_7})
