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
static void t_weekly_plain(ctest_t *test) { advice_followed_run_pairs(test, "Q", "s~<qVd"); }
static void t_weekly_neighbour(ctest_t *test) { advice_followed_run_pairs(test, "QN", "s~<qVd"); }
static void t_weekly_batch(ctest_t *test) { advice_followed_run_pairs(test, "QB", "s~<qVd"); }

CTEST_SUITE("posting_advice_followed",
            {"the_histories_a_reader_found", t_the_histories_a_reader_found},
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
            {"weekly_plain", t_weekly_plain},
            {"weekly_neighbour", t_weekly_neighbour},
            {"weekly_batch", t_weekly_batch})
