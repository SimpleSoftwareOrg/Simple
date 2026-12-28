#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_advice_kit.h"

static void t_the_histories_a_reader_found(ctest_t *test) {
    static const char *const STORIES[] = {
        "hd", "hV", "Zd", "ZV", "hdU", "hCqm", "hSOR", "hHPd", "Zq", "hq", "Wq", "ZJaF", "hJaF"
    };
    advice_stats_reset();
    advice_set_reporter(NULL);
    advice_check_followed_stories(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
    CHECK(test, advice_stats_get()->ways > 20u);
}

static void t_planned_word(ctest_t *test) { advice_run_followed_pairs(test, "h", "q"); }
static void t_planned_prices(ctest_t *test) { advice_run_followed_pairs(test, "h", "JF"); }
static void t_planned_event_moved(ctest_t *test) { advice_run_followed_pairs(test, "h", "m"); }
static void t_planned_event_named(ctest_t *test) { advice_run_followed_pairs(test, "h", "RH"); }
static void t_planned_ends(ctest_t *test) { advice_run_followed_pairs(test, "h", "EkzP"); }
static void t_planned_place_changed(ctest_t *test) { advice_run_followed_pairs(test, "h", "V"); }
static void t_planned_place_gone(ctest_t *test) { advice_run_followed_pairs(test, "h", "d"); }
static void t_planned_place_and_edit(ctest_t *test) { advice_run_followed_pairs(test, "h", "C"); }
static void t_planned_person(ctest_t *test) { advice_run_followed_pairs(test, "h", "werS"); }
static void t_no_event_word(ctest_t *test) { advice_run_followed_pairs(test, "Z", "q"); }
static void t_no_event_prices(ctest_t *test) { advice_run_followed_pairs(test, "Z", "JF"); }
static void t_no_event_place_changed(ctest_t *test) { advice_run_followed_pairs(test, "Z", "V"); }
static void t_no_event_place_gone(ctest_t *test) { advice_run_followed_pairs(test, "Z", "d"); }
static void t_no_event_person(ctest_t *test) { advice_run_followed_pairs(test, "Z", "we"); }
static void t_online_approved(ctest_t *test) { advice_run_followed_pairs(test, "le", "a"); }
static void t_online_word(ctest_t *test) { advice_run_followed_pairs(test, "le", "q"); }
static void t_online_prices(ctest_t *test) { advice_run_followed_pairs(test, "le", "F"); }
static void t_online_event_moved(ctest_t *test) { advice_run_followed_pairs(test, "l", "m"); }
static void t_online_event_named(ctest_t *test) { advice_run_followed_pairs(test, "l", "R"); }
static void t_online_event_late(ctest_t *test) { advice_run_followed_pairs(test, "l", "He"); }
static void t_online_place_changed(ctest_t *test) { advice_run_followed_pairs(test, "l", "V"); }
static void t_online_place_gone(ctest_t *test) { advice_run_followed_pairs(test, "l", "d"); }
static void t_online_person(ctest_t *test) { advice_run_followed_pairs(test, "l", "Cw"); }

CTEST_SUITE("posting_advice_followed",
            {"the_histories_a_reader_found", t_the_histories_a_reader_found},
            {"planned_word", t_planned_word},
            {"planned_prices", t_planned_prices},
            {"planned_event_moved", t_planned_event_moved},
            {"planned_event_named", t_planned_event_named},
            {"planned_ends", t_planned_ends},
            {"planned_place_changed", t_planned_place_changed},
            {"planned_place_gone", t_planned_place_gone},
            {"planned_place_and_edit", t_planned_place_and_edit},
            {"planned_person", t_planned_person},
            {"no_event_word", t_no_event_word},
            {"no_event_prices", t_no_event_prices},
            {"no_event_place_changed", t_no_event_place_changed},
            {"no_event_place_gone", t_no_event_place_gone},
            {"no_event_person", t_no_event_person},
            {"online_approved", t_online_approved},
            {"online_word", t_online_word},
            {"online_prices", t_online_prices},
            {"online_event_moved", t_online_event_moved},
            {"online_event_named", t_online_event_named},
            {"online_event_late", t_online_event_late},
            {"online_place_changed", t_online_place_changed},
            {"online_place_gone", t_online_place_gone},
            {"online_person", t_online_person})
