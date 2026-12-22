#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"
#include "systems/posting/editorial/drafting/tests/drafting_evict_kit.h"

enum { HEAL_NOW_S = 1800000000, HEAL_DAY_S = 86400, HEAL_YEAR_S = 31536000, HEAL_HISTORY = 500, HEAL_ROOM = 4096 };

static drafting_state heal_first;
static unsigned char heal_drafts[HEAL_ROOM];

static bool heal_open(void) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = "en"};
    if (!drafting_bench_open()) return false;
    if (drafting_bench_enable_channel(1, 1, "one") != EVTEST_OK) return false;
    if (drafting_bench_set_route(&route) != EVTEST_OK) return false;
    drafting_bench_set_time(HEAL_NOW_S);
    if (drafting_bench_tick(HEAL_NOW_S) != EVTEST_OK) return false;
    drafting_bench_forget();
    return true;
}

static bool heal_fold_wakes(void) {
    uint32_t len = 0;
    const unsigned char *wake = drafting_bench_record(EDITORIAL_CLOCK_WAKE, 0, &len);
    if (wake == NULL) return true;
    return drafting_bench_fold(EDITORIAL_CLOCK_WAKE, wake, len, true) == EVTEST_OK;
}

static evtest_rc heal_put(uint32_t number, int64_t start_utc, uint8_t status, int64_t time_s) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + 3600, .brand = 1};
    event.status = status;
    drafting_evict_id(event.event_id, number);
    drafting_bench_set_time(time_s);
    drafting_bench_set_source(100u + number);
    return drafting_bench_put_event(&event);
}

static uint32_t heal_tick(int64_t at_s) {
    drafting_bench_forget();
    drafting_bench_set_time(at_s);
    if (drafting_bench_tick(HEAL_NOW_S) != EVTEST_OK) return UINT32_MAX;
    return drafting_bench_count(EDITORIAL_DRAFT_WANTED);
}

static void t_five_hundred_history_facts_ask_for_one_tick(ctest_t *test) {
    uint32_t asked = 0;
    CHECK(test, heal_open());
    for (uint32_t number = 1; number <= HEAL_HISTORY; number++) {
        drafting_bench_forget();
        CHECK_EQ_I64(test, heal_put(number, HEAL_NOW_S - 9 * HEAL_DAY_S, DRAFTING_STATUS_PUBLISHED, HEAL_NOW_S - 60), EVTEST_OK);
        asked += drafting_bench_count(EDITORIAL_CLOCK_WAKE);
        CHECK_EQ_U64(test, drafting_bench_total(), drafting_bench_count(EDITORIAL_CLOCK_WAKE));
        CHECK(test, heal_fold_wakes());
    }
    CHECK_EQ_U64(test, asked, 1);
    CHECK_EQ_U64(test, drafting_bench_state()->wake_s, 1);
}

static uint32_t heal_wait_asked(void) {
    clock_wake wake = {0};
    uint32_t len = 0;
    const unsigned char *raw = drafting_bench_record(EDITORIAL_CLOCK_WAKE, 0, &len);
    if (raw != NULL && len == sizeof wake) memcpy(&wake, raw, sizeof wake);
    return wake.after_s;
}

static void t_a_quiet_tick_with_a_route_on_asks_for_one_in_an_hour(ctest_t *test) {
    CHECK(test, heal_open());
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 1), 0);
    CHECK_EQ_U64(test, drafting_bench_total(), 1);
    CHECK_EQ_U64(test, heal_wait_asked(), 3600);
    CHECK(test, heal_fold_wakes());
    CHECK_EQ_U64(test, drafting_bench_state()->wake_s, 3600);
    drafting_bench_forget();
    CHECK_EQ_I64(test, heal_put(2, HEAL_NOW_S - 9 * HEAL_DAY_S, DRAFTING_STATUS_PUBLISHED, HEAL_NOW_S - 60), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1);
}

static void t_a_route_switched_on_with_nothing_held_asks_for_a_tick(ctest_t *test) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 1, .lang = "en"};
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_total(), 1);
    CHECK_EQ_U64(test, heal_wait_asked(), 1);
}

static void t_no_route_switched_on_asks_for_no_tick(ctest_t *test) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1, .enabled = 0, .lang = "en"};
    CHECK(test, drafting_bench_open());
    CHECK_EQ_I64(test, drafting_bench_enable_channel(1, 1, "one"), EVTEST_OK);
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S), 0);
    CHECK_EQ_U64(test, drafting_bench_total(), 0);
    CHECK(test, heal_open());
    CHECK_EQ_I64(test, drafting_bench_set_route(&route), EVTEST_OK);
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 1), 0);
    CHECK_EQ_U64(test, drafting_bench_total(), 0);
}

static bool heal_history(void) {
    int64_t past = HEAL_NOW_S - 60;
    int64_t soon = HEAL_NOW_S + HEAL_DAY_S;
    uint8_t removed[16];
    drafting_evict_id(removed, 6);
    if (heal_put(1, soon, DRAFTING_STATUS_PUBLISHED, past) != EVTEST_OK) return false;
    if (heal_put(2, HEAL_NOW_S + HEAL_YEAR_S, DRAFTING_STATUS_PUBLISHED, past) != EVTEST_OK) return false;
    if (heal_put(3, HEAL_NOW_S - HEAL_DAY_S, DRAFTING_STATUS_PUBLISHED, past) != EVTEST_OK) return false;
    if (heal_put(4, soon, DRAFTING_STATUS_CANCELLED, past) != EVTEST_OK) return false;
    if (heal_put(5, soon, DRAFTING_STATUS_HIDDEN, past) != EVTEST_OK) return false;
    if (heal_put(6, soon, DRAFTING_STATUS_PUBLISHED, past) != EVTEST_OK) return false;
    drafting_bench_set_source(200);
    return drafting_bench_remove_event(removed) == EVTEST_OK;
}

static bool heal_tick_and_keep(ctest_t *test, uint32_t *len) {
    const unsigned char *draft;
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 1), 1);
    draft = drafting_bench_record(EDITORIAL_DRAFT_WANTED, 0, len);
    if (draft == NULL || *len > HEAL_ROOM) return false;
    memcpy(heal_drafts, draft, *len);
    return drafting_bench_fold_emitted_drafts();
}

static void t_a_tick_after_history_drafts_what_a_restart_would(ctest_t *test) {
    uint32_t first_len = 0;
    uint32_t again_len = 0;
    uint8_t wanted[16];
    editorial_draft_wanted made;
    drafting_evict_id(wanted, 1);
    CHECK(test, heal_open() && heal_history());
    CHECK(test, heal_tick_and_keep(test, &first_len));
    memcpy(&made, heal_drafts, sizeof made);
    CHECK_EQ_I64(test, memcmp(made.event_id, wanted, 16), 0);
    heal_first = *drafting_bench_state();
    CHECK(test, heal_open() && heal_history());
    CHECK(test, drafting_bench_restart());
    CHECK(test, heal_tick_and_keep(test, &again_len));
    CHECK_EQ_U64(test, again_len, first_len);
    CHECK_EQ_I64(test, memcmp(&heal_first, drafting_bench_state(), sizeof heal_first), 0);
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 2), 0);
}

static void heal_wrong_tick(ctest_t *test, int64_t wrong_s) {
    CHECK(test, heal_open() && heal_history());
    CHECK_EQ_U64(test, heal_tick(wrong_s), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_WITHDRAW_WANTED) + drafting_bench_count(EDITORIAL_STALE_WANTED), 0);
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 1), 1);
    CHECK_EQ_I64(test, posting_event_times_now(&drafting_bench_state()->times), HEAL_NOW_S + 1);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 2), 0);
}

static void t_a_tick_far_ahead_loses_nothing(ctest_t *test) {
    heal_wrong_tick(test, HEAL_NOW_S + 50 * (int64_t)HEAL_YEAR_S);
    heal_wrong_tick(test, HEAL_NOW_S + 300 * (int64_t)HEAL_DAY_S);
}

static void t_a_tick_a_year_back_loses_nothing(ctest_t *test) {
    heal_wrong_tick(test, HEAL_NOW_S - (int64_t)HEAL_YEAR_S);
}

static void t_a_clock_set_back_an_hour_drafts_nothing_twice(ctest_t *test) {
    CHECK(test, heal_open() && heal_history());
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 7200), 1);
    CHECK(test, drafting_bench_fold_emitted_drafts());
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 3600), 0);
    CHECK_EQ_U64(test, drafting_bench_total(), drafting_bench_count(EDITORIAL_CLOCK_WAKE));
    CHECK_EQ_I64(test, posting_event_times_now(&drafting_bench_state()->times), HEAL_NOW_S + 3600);
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 7200), 0);
}

static void t_the_tick_after_a_fact_ahead_drafts_what_came_in_while_blind(ctest_t *test) {
    CHECK(test, heal_open());
    CHECK_EQ_I64(test, heal_put(9, HEAL_NOW_S - HEAL_DAY_S, DRAFTING_STATUS_PUBLISHED, HEAL_NOW_S + 300 * HEAL_DAY_S), EVTEST_OK);
    drafting_bench_forget();
    CHECK_EQ_I64(test, heal_put(1, HEAL_NOW_S + HEAL_DAY_S, DRAFTING_STATUS_PUBLISHED, HEAL_NOW_S + 5), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1);
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 6), 1);
    CHECK_EQ_I64(test, posting_event_times_now(&drafting_bench_state()->times), HEAL_NOW_S + 6);
    CHECK_EQ_I64(test, drafting_bench_state()->last_now_utc, HEAL_NOW_S + 6);
}

static void t_a_tick_far_ahead_asks_for_the_next_within_an_hour(ctest_t *test) {
    CHECK(test, heal_open());
    CHECK_EQ_I64(test, heal_put(1, HEAL_NOW_S + 40 * HEAL_DAY_S, DRAFTING_STATUS_PUBLISHED, HEAL_NOW_S + 1), EVTEST_OK);
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 2), 0);
    CHECK_EQ_U64(test, heal_wait_asked(), 3600);
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 300 * (int64_t)HEAL_DAY_S), 0);
    CHECK_EQ_U64(test, heal_wait_asked(), 3600);
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 3602), 0);
    CHECK_EQ_U64(test, heal_wait_asked(), 3600);
    CHECK_EQ_U64(test, heal_tick(HEAL_NOW_S + 11 * HEAL_DAY_S), 1);
}

CTEST_SUITE("drafting_heal",
            {"a_tick_far_ahead_asks_for_the_next_within_an_hour", t_a_tick_far_ahead_asks_for_the_next_within_an_hour},
            {"five_hundred_history_facts_ask_for_one_tick", t_five_hundred_history_facts_ask_for_one_tick},
            {"a_quiet_tick_with_a_route_on_asks_for_one_in_an_hour", t_a_quiet_tick_with_a_route_on_asks_for_one_in_an_hour},
            {"a_route_switched_on_with_nothing_held_asks_for_a_tick", t_a_route_switched_on_with_nothing_held_asks_for_a_tick},
            {"no_route_switched_on_asks_for_no_tick", t_no_route_switched_on_asks_for_no_tick},
            {"a_tick_after_history_drafts_what_a_restart_would", t_a_tick_after_history_drafts_what_a_restart_would},
            {"a_tick_far_ahead_loses_nothing", t_a_tick_far_ahead_loses_nothing},
            {"a_tick_a_year_back_loses_nothing", t_a_tick_a_year_back_loses_nothing},
            {"a_clock_set_back_an_hour_drafts_nothing_twice", t_a_clock_set_back_an_hour_drafts_nothing_twice},
            {"the_tick_after_a_fact_ahead_drafts_what_came_in_while_blind",
             t_the_tick_after_a_fact_ahead_drafts_what_came_in_while_blind})
