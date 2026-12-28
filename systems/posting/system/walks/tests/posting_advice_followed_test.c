#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static const char ADVICE_FOLLOWED_SECONDS[] = "qmRHPVdUFwerSs~<";

static void advice_followed_run_pairs(ctest_t *test, const char *start, const char *firsts) {
    advice_stats_reset();
    advice_set_reporter(NULL);
    advice_check_followed_slice(test, start, firsts, ADVICE_FOLLOWED_SECONDS);
    CHECK(test, advice_stats_get()->ways > 0u);
    CHECK(test, advice_stats_get()->calls > 0u);
}

static void t_the_histories_a_reader_found(ctest_t *test) {
    static const char *const STORIES[] = {
        "hd", "hV", "Zd", "ZV", "hdU", "hCqm", "hSOR", "hHPd", "Zq", "hq", "Wq", "ZJaF", "hJaF"
    };
    advice_stats_reset();
    advice_set_reporter(NULL);
    advice_check_followed_stories(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
    CHECK(test, advice_stats_get()->ways > 20u);
}

static void t_the_refused_steps_a_new_person_meets(ctest_t *test) {
    static const char *const STORIES[] = {"hk", "hz", "WH", "shk", "shz", "sWH", "3x", "4x", "s3x", "s4x"};
    advice_stats_reset();
    advice_set_reporter(NULL);
    for (size_t index = 0u; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        advice_check_history(test, STORIES[index], 0u, ADVICE_SETUP_PLAIN);
        advice_check_history(test, STORIES[index], 5u, ADVICE_SETUP_PLAIN);
    }
    CHECK(test, advice_stats_get()->ways > 5u);
}

static void t_planned_rules(ctest_t *test) { advice_followed_run_pairs(test, "h", "qJF"); }
static void t_planned_event(ctest_t *test) { advice_followed_run_pairs(test, "h", "mRH"); }
static void t_planned_ends(ctest_t *test) { advice_followed_run_pairs(test, "h", "EkzP"); }
static void t_planned_place(ctest_t *test) { advice_followed_run_pairs(test, "h", "VdC"); }
static void t_planned_person(ctest_t *test) { advice_followed_run_pairs(test, "h", "werS"); }
static void t_no_event_rules(ctest_t *test) { advice_followed_run_pairs(test, "Z", "qJF"); }
static void t_no_event_place(ctest_t *test) { advice_followed_run_pairs(test, "Z", "Vdwe"); }
static void t_online_rules(ctest_t *test) { advice_followed_run_pairs(test, "le", "aqF"); }
static void t_online_event(ctest_t *test) { advice_followed_run_pairs(test, "l", "mR"); }
static void t_online_event_late(ctest_t *test) { advice_followed_run_pairs(test, "l", "He"); }
static void t_online_place(ctest_t *test) { advice_followed_run_pairs(test, "l", "VdCw"); }
static void t_weekly_plain_held(ctest_t *test) { advice_followed_run_pairs(test, "Q", "s~"); }
static void t_weekly_plain_rules(ctest_t *test) { advice_followed_run_pairs(test, "Q", "<q"); }
static void t_weekly_plain_place(ctest_t *test) { advice_followed_run_pairs(test, "Q", "Vd"); }
static void t_weekly_neighbour_held(ctest_t *test) { advice_followed_run_pairs(test, "QN", "s~"); }
static void t_weekly_neighbour_rules(ctest_t *test) { advice_followed_run_pairs(test, "QN", "<q"); }
static void t_weekly_neighbour_place(ctest_t *test) { advice_followed_run_pairs(test, "QN", "Vd"); }
static void t_weekly_batch_held(ctest_t *test) { advice_followed_run_pairs(test, "QB", "s~"); }
static void t_weekly_batch_rules(ctest_t *test) { advice_followed_run_pairs(test, "QB", "<q"); }
static void t_weekly_batch_place(ctest_t *test) { advice_followed_run_pairs(test, "QB", "Vd"); }

CTEST_SUITE("posting_advice_followed",
            {"the_histories_a_reader_found", t_the_histories_a_reader_found},
            {"the_refused_steps_a_new_person_meets", t_the_refused_steps_a_new_person_meets},
            {"planned_rules", t_planned_rules},
            {"planned_event", t_planned_event},
            {"planned_ends", t_planned_ends},
            {"planned_place", t_planned_place},
            {"planned_person", t_planned_person},
            {"no_event_rules", t_no_event_rules},
            {"no_event_place", t_no_event_place},
            {"online_rules", t_online_rules},
            {"online_event", t_online_event},
            {"online_event_late", t_online_event_late},
            {"online_place", t_online_place},
            {"weekly_plain_held", t_weekly_plain_held},
            {"weekly_plain_rules", t_weekly_plain_rules},
            {"weekly_plain_place", t_weekly_plain_place},
            {"weekly_neighbour_held", t_weekly_neighbour_held},
            {"weekly_neighbour_rules", t_weekly_neighbour_rules},
            {"weekly_neighbour_place", t_weekly_neighbour_place},
            {"weekly_batch_held", t_weekly_batch_held},
            {"weekly_batch_rules", t_weekly_batch_rules},
            {"weekly_batch_place", t_weekly_batch_place})
