#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static const char ADVICE_PAIR_ACTS[] = "clfxvbaerwpmRHPkzCDTOSYVdGUqJF";
static const char ADVICE_PAIR_SECONDS[] = "VdUqFmRHPwea";
static const char ADVICE_WEEKLY_ACTS[] = "s~<^qVd";

static void advice_pairs_log(ctest_t *test, const advice_context *context,
                             uint8_t kind, const char *detail) {
    (void)test;
    (void)fprintf(stderr, "PAIR[%u] hist='%s' delay=%u tool=%u: %.220s\n",
                  (unsigned)kind, context->history, (unsigned)context->delay_s,
                  (unsigned)context->tool, detail);
}

static const advice_report_ops advice_pairs_log_ops = {.report = advice_pairs_log};

static void advice_pairs_run(ctest_t *test, const char *start, size_t first_idx, const char *case_name) {
    char history[16];
    advice_stats_reset();
    advice_set_reporter(&advice_pairs_log_ops);
    for (size_t first = first_idx; first < first_idx + 1u && ADVICE_PAIR_ACTS[first] != '\0'; first++) {
        for (size_t second = 0u; ADVICE_PAIR_SECONDS[second] != '\0'; second++) {
            (void)snprintf(history, sizeof history, "%s%c%c", start,
                           ADVICE_PAIR_ACTS[first], ADVICE_PAIR_SECONDS[second]);
            advice_check_history(test, history, 0u, ADVICE_SETUP_PLAIN);
            advice_check_history(test, history, 5u, ADVICE_SETUP_PLAIN);
        }
    }
    CHECK(test, advice_stats_get()->histories >= 1u);
    advice_set_reporter(NULL);
    advice_case_done(test, ADVICE_PROGRAM_PAIRS, case_name);
}

static void advice_weekly_start(ctest_t *test, const char *start, const char *case_name) {
    char history[16];
    advice_stats_reset();
    advice_set_reporter(&advice_pairs_log_ops);
    advice_check_history(test, start, 0u, ADVICE_SETUP_PLAIN);
    for (size_t index = 0u; ADVICE_WEEKLY_ACTS[index] != '\0'; index++) {
        (void)snprintf(history, sizeof history, "%s%c", start, ADVICE_WEEKLY_ACTS[index]);
        advice_check_history(test, history, 0u, ADVICE_SETUP_PLAIN);
    }
    CHECK(test, advice_stats_get()->histories >= 1u);
    advice_set_reporter(NULL);
    advice_case_done(test, ADVICE_PROGRAM_PAIRS, case_name);
}

static void t_advice_pairs_plain_head(ctest_t *test) { advice_pairs_run(test, "", 0u, "plain_head"); }
static void t_advice_pairs_plain_mid(ctest_t *test) { advice_pairs_run(test, "", 12u, "plain_mid"); }
static void t_advice_pairs_plain_tail(ctest_t *test) { advice_pairs_run(test, "", 20u, "plain_tail"); }
static void t_advice_pairs_hand_head(ctest_t *test) { advice_pairs_run(test, "h", 0u, "hand_head"); }
static void t_advice_pairs_hand_tail(ctest_t *test) { advice_pairs_run(test, "h", 15u, "hand_tail"); }
static void t_advice_pairs_later_head(ctest_t *test) { advice_pairs_run(test, "Z", 12u, "later_head"); }
static void t_advice_pairs_later_tail(ctest_t *test) { advice_pairs_run(test, "Z", 15u, "later_tail"); }
static void t_advice_pairs_no_event(ctest_t *test) { advice_pairs_run(test, "n", 0u, "no_event"); }
static void t_advice_pairs_no_event_tail(ctest_t *test) { advice_pairs_run(test, "n", 20u, "no_event_tail"); }
static void t_advice_pairs_week(ctest_t *test) { advice_pairs_run(test, "W", 12u, "week"); }
static void t_advice_pairs_week_tail(ctest_t *test) { advice_pairs_run(test, "W", 20u, "week_tail"); }
static void t_advice_pairs_week_none(ctest_t *test) { advice_pairs_run(test, "Q", 24u, "week_none"); }
static void t_advice_pairs_twin(ctest_t *test) { advice_pairs_run(test, "2", 0u, "twin"); }
static void t_advice_pairs_google(ctest_t *test) { advice_pairs_run(test, "3", 0u, "google"); }
static void t_advice_pairs_facebook(ctest_t *test) { advice_pairs_run(test, "4", 0u, "facebook"); }

static void t_advice_weekly_q(ctest_t *test) { advice_weekly_start(test, "Q", "weekly_q"); }
static void t_advice_weekly_qb(ctest_t *test) { advice_weekly_start(test, "QB", "weekly_qb"); }
static void t_advice_weekly_qpl(ctest_t *test) { advice_weekly_start(test, "Qpl", "weekly_qpl"); }
static void t_advice_weekly_nlwea(ctest_t *test) { advice_weekly_start(test, "nlwea", "weekly_nlwea"); }

CTEST_SUITE("posting_advice_pairs",
            {"plain_head", t_advice_pairs_plain_head},
            {"plain_mid", t_advice_pairs_plain_mid},
            {"plain_tail", t_advice_pairs_plain_tail},
            {"hand_head", t_advice_pairs_hand_head},
            {"hand_tail", t_advice_pairs_hand_tail},
            {"later_head", t_advice_pairs_later_head},
            {"later_tail", t_advice_pairs_later_tail},
            {"no_event", t_advice_pairs_no_event},
            {"no_event_tail", t_advice_pairs_no_event_tail},
            {"week", t_advice_pairs_week},
            {"week_tail", t_advice_pairs_week_tail},
            {"week_none", t_advice_pairs_week_none},
            {"twin", t_advice_pairs_twin},
            {"google", t_advice_pairs_google},
            {"facebook", t_advice_pairs_facebook},
            {"weekly_q", t_advice_weekly_q},
            {"weekly_qb", t_advice_weekly_qb},
            {"weekly_qpl", t_advice_weekly_qpl},
            {"weekly_nlwea", t_advice_weekly_nlwea})
