#include <string.h>

#include "apps/factory/first/tests/first_kit.h"
#include "ctest/ctest.h"

enum { HOUR_S = 3600, DAY_S = 86400, SOON_S = 60, LONG_AGO_S = 500000 };

static run_ledger_row *put(uint64_t run_id, uint8_t phase, uint32_t ago_s) {
    const first_kit_run run = {.title = "Say it", .run_id = run_id, .project = 1, .ago_s = ago_s, .phase = phase};
    return first_kit_add(&run);
}

static uint32_t waiting(void) {
    first_kit_fill();
    return first_kit_facts.foryou.head.total;
}

static uint32_t news(void) {
    first_kit_fill();
    return first_kit_facts.news.head.total;
}

static uint32_t working(void) {
    first_kit_fill();
    return first_kit_facts.agents.head.total;
}

static void t_a_finished_patch_waits_and_the_oldest_is_first(ctest_t *test) {
    first_kit_open();
    (void)put(1, RUN_PHASE_READY, HOUR_S);
    (void)put(2, RUN_PHASE_READY, 2 * HOUR_S);
    (void)put(3, RUN_PHASE_READY, SOON_S);
    CHECK_EQ_U64(test, waiting(), 3);
    CHECK_EQ_U64(test, first_kit_facts.foryou.rows[0].key, 2);
    CHECK_EQ_U64(test, first_kit_facts.foryou.rows[1].key, 1);
    CHECK_EQ_U64(test, first_kit_facts.foryou.rows[2].key, 3);
    CHECK_EQ_U64(test, first_kit_facts.foryou.rows[0].since_s, FIRST_KIT_NOW_S - 2 * HOUR_S);
    CHECK_EQ_U64(test, news() + working(), 0);
}

static void t_what_nobody_can_answer_does_not_wait(ctest_t *test) {
    first_kit_open();
    put(1, RUN_PHASE_READY, HOUR_S)->verdict = RUN_PATCH_EMPTY;
    put(2, RUN_PHASE_READY, HOUR_S)->refused = 1;
    (void)put(3, RUN_PHASE_DISCARDED, HOUR_S);
    (void)put(4, RUN_PHASE_FAILED, HOUR_S);
    (void)put(5, RUN_PHASE_RUNNING, HOUR_S);
    CHECK_EQ_U64(test, waiting(), 0);
    CHECK_EQ_U64(test, working(), 1);
}

static void t_an_unfinished_run_is_not_called_finished(ctest_t *test) {
    run_ledger_row *row;
    first_kit_open();
    row = put(1, RUN_PHASE_READY, HOUR_S);
    CHECK(test, first_kit_draws() && first_kit_has("Clock, finished run, waits 1 h\""));
    row->outcome = RUN_AGENT_TIMEOUT;
    CHECK(test, first_kit_draws() && first_kit_has("Clock, unfinished run, waits 1 h, the agent ran out of time\""));
}

static void t_a_patch_sent_back_waits_no_more(ctest_t *test) {
    run_ledger_row *later;
    first_kit_open();
    (void)put(1, RUN_PHASE_READY, HOUR_S);
    later = put(2, RUN_PHASE_RUNNING, SOON_S);
    later->parent = 1;
    CHECK_EQ_U64(test, waiting(), 0);
    later->phase = RUN_PHASE_FAILED;
    later->verdict = RUN_PATCH_EMPTY;
    CHECK_EQ_U64(test, waiting(), 1);
    CHECK_EQ_U64(test, first_kit_facts.foryou.rows[0].key, 1);
    later->phase = RUN_PHASE_READY;
    later->verdict = RUN_PATCH_GOOD;
    CHECK_EQ_U64(test, waiting(), 1);
    CHECK_EQ_U64(test, first_kit_facts.foryou.rows[0].key, 2);
}

static void t_more_than_fit_are_counted(ctest_t *test) {
    first_kit_open();
    for (uint32_t index = 0; index < PANEL_LIST_MOST + 2; index++) (void)put(index + 1, RUN_PHASE_READY, HOUR_S - index);
    CHECK_EQ_U64(test, waiting(), PANEL_LIST_MOST + 2);
    CHECK_EQ_U64(test, first_kit_facts.foryou.count, PANEL_LIST_MOST);
    CHECK_EQ_U64(test, first_kit_facts.foryou.rows[0].key, 1);
    CHECK(test, first_kit_draws() && first_kit_has("Waiting for your answer (14)") && first_kit_has("\"2 more\""));
}

static void t_news_are_published_or_merged_whatever_their_age(ctest_t *test) {
    first_kit_open();
    first_kit_pull(put(1, RUN_PHASE_PUBLISHED, DAY_S), RUN_PULL_MERGED);
    first_kit_pull(put(2, RUN_PHASE_PUBLISHED, HOUR_S), RUN_PULL_CLOSED);
    first_kit_pull(put(3, RUN_PHASE_PUBLISHED, HOUR_S), RUN_PULL_OPEN);
    first_kit_pull(put(4, RUN_PHASE_PUBLISHED, SOON_S), 0);
    CHECK_EQ_U64(test, news(), 2);
    CHECK_EQ_U64(test, first_kit_facts.news.rows[0].since_s + first_kit_facts.news.rows[1].since_s, 0);
    CHECK_EQ_U64(test, first_kit_facts.news.rows[0].key, 3);
    CHECK_EQ_U64(test, first_kit_facts.news.rows[0].kind, PANEL_ENTRY_PUBLISHED);
    CHECK_EQ_U64(test, first_kit_facts.news.rows[1].key, 1);
    CHECK_EQ_U64(test, first_kit_facts.news.rows[1].kind, PANEL_ENTRY_LANDED);
}

static void t_one_pull_request_is_one_piece_of_news(ctest_t *test) {
    run_ledger_row *second;
    first_kit_open();
    first_kit_pull(put(1, RUN_PHASE_PUBLISHED, HOUR_S), RUN_PULL_OPEN);
    second = put(2, RUN_PHASE_PUBLISHED, SOON_S);
    first_kit_pull(second, RUN_PULL_OPEN);
    second->pull = first_kit_ledger.rows[0].pull;
    CHECK_EQ_U64(test, news(), 1);
    CHECK_EQ_U64(test, first_kit_facts.news.rows[0].key, 2);
    second->project = 2;
    CHECK_EQ_U64(test, news(), 2);
}

static void t_the_checks_are_counted(ctest_t *test) {
    run_ledger_row *row;
    first_kit_open();
    row = put(1, RUN_PHASE_PUBLISHED, HOUR_S);
    first_kit_pull(row, RUN_PULL_OPEN);
    CHECK(test, first_kit_draws() && first_kit_has("Clock, published, its checks are not known yet"));
    row->total = 28;
    row->passed = 28;
    CHECK(test, first_kit_draws() && first_kit_has("Clock, published, 28 of 28 checks passed\""));
    row->failed = 1;
    CHECK(test, first_kit_draws() && first_kit_has("1 of 28 checks failed"));
}

static void t_trouble_of_a_pull_request_is_said(ctest_t *test) {
    run_ledger_row *row;
    first_kit_open();
    row = put(1, RUN_PHASE_PUBLISHED, HOUR_S);
    first_kit_pull(row, RUN_PULL_OPEN);
    row->merge = RUN_MERGE_CONFLICT;
    CHECK(test, first_kit_draws() && first_kit_has("does not fit on main any more"));
    row->pull_state = RUN_PULL_MERGED;
    CHECK(test, first_kit_draws() && first_kit_has("Clock, on main\"") && !first_kit_has("does not fit"));
}

static void t_an_entry_names_project_title_and_report(ctest_t *test) {
    run_ledger_row *row;
    first_kit_open();
    row = put(1, RUN_PHASE_READY, HOUR_S);
    first_kit_says(row, "Done. The clock shows seconds now. More.");
    CHECK(test, first_kit_draws() && first_kit_has("\"title\":\"Say it\",\"says\":\"Done. The clock shows seconds now.\",\"note\":\"Clock, "));
    row->project = 9;
    row->title_bytes = 0;
    CHECK(test, first_kit_draws() && first_kit_has("\"title\":\"Issue 101\"") && first_kit_has("project 9, "));
    first_kit_sight.projects = NULL;
    row->said.hash[0] = UINT8_MAX;
    CHECK(test, first_kit_draws() && first_kit_has("project 9, ") && first_kit_has("No report of the agent is known here."));
}

static void t_an_entry_carries_its_own_run(ctest_t *test) {
    first_kit_open();
    (void)put(41, RUN_PHASE_READY, HOUR_S);
    (void)put(42, RUN_PHASE_RUNNING, HOUR_S);
    first_kit_pull(put(43, RUN_PHASE_PUBLISHED, HOUR_S), RUN_PULL_OPEN);
    CHECK(test, first_kit_draws() && first_kit_has("{\"id\":\"41\",\"title\":\"Say it\""));
    CHECK(test, first_kit_has("{\"id\":\"42\",\"title\":\"Say it\"") && first_kit_has("{\"id\":\"43\",\"title\":\"Say it\""));
}

static void t_a_report_is_read_once(ctest_t *test) {
    run_ledger_row *second;
    first_kit_open();
    first_kit_says(put(1, RUN_PHASE_READY, HOUR_S), "The clock shows seconds now.");
    second = put(2, RUN_PHASE_READY, SOON_S);
    first_kit_says(second, "The kettle whistles again.");
    CHECK_EQ_U64(test, waiting() + first_kit_reads, 4);
    CHECK_EQ_U64(test, waiting() + first_kit_reads, 4);
    CHECK(test, first_kit_draws() && first_kit_has("shows seconds now.") && first_kit_has("whistles again."));
    CHECK_EQ_U64(test, first_kit_reads, 2);
    second->said.hash[FIRST_HASH - 1] = 1;
    CHECK_EQ_U64(test, waiting() + first_kit_reads, 5);
    second->said.hash[0] = UINT8_MAX;
    CHECK_EQ_U64(test, waiting() + waiting() + first_kit_reads, 9);
}

static void t_an_agent_at_work_says_what_it_does(ctest_t *test) {
    first_kit_open();
    (void)put(1, RUN_PHASE_PREPARING, SOON_S);
    (void)put(2, RUN_PHASE_RUNNING, HOUR_S);
    (void)put(3, RUN_PHASE_HARVESTING, 2 * SOON_S);
    (void)put(4, RUN_PHASE_PUBLISHING, LONG_AGO_S);
    CHECK_EQ_U64(test, working(), 4);
    CHECK_EQ_U64(test, first_kit_facts.agents.rows[0].key, 4);
    CHECK_EQ_U64(test, first_kit_facts.agents.rows[1].key, 2);
    CHECK(test, first_kit_draws() && first_kit_has("gets the code ready") && first_kit_has("the agent works, for 1 h"));
    CHECK(test, first_kit_has("the change is collected and checked\"") && first_kit_has("is being published\""));
}

static void t_a_run_that_is_stuck_says_so(ctest_t *test) {
    run_ledger_row *row;
    first_kit_open();
    row = put(1, RUN_PHASE_HARVESTING, HOUR_S);
    row->stage = RUN_STAGE_HARVEST;
    row->reason = RUN_PATCH_WHY_CONTAINER;
    CHECK(test, first_kit_draws() && first_kit_has("Clock, nothing is collected, the agent's container could not be removed\""));
    CHECK(test, !first_kit_has("the change is collected"));
}

static void t_without_a_clock_or_runs_nothing_is_claimed(ctest_t *test) {
    first_kit_open();
    CHECK(test, first_kit_draws() && first_kit_has("Nothing waits for you") && !first_kit_has("Not known"));
    first_kit_sight.ledger = NULL;
    CHECK(test, first_kit_draws() && first_kit_has("Not known") && !first_kit_has("Nothing waits for you"));
    first_kit_sight.ledger = &first_kit_ledger;
    first_kit_view.now_us = 0;
    CHECK(test, first_kit_draws() && first_kit_has("Not known") && !first_kit_has("Nothing waits for you"));
}

CTEST_SUITE("first_facts",
            {"a_finished_patch_waits_and_the_oldest_is_first", t_a_finished_patch_waits_and_the_oldest_is_first},
            {"what_nobody_can_answer_does_not_wait", t_what_nobody_can_answer_does_not_wait},
            {"an_unfinished_run_is_not_called_finished", t_an_unfinished_run_is_not_called_finished},
            {"a_patch_sent_back_waits_no_more", t_a_patch_sent_back_waits_no_more},
            {"more_than_fit_are_counted", t_more_than_fit_are_counted},
            {"news_are_published_or_merged_whatever_their_age", t_news_are_published_or_merged_whatever_their_age},
            {"one_pull_request_is_one_piece_of_news", t_one_pull_request_is_one_piece_of_news},
            {"the_checks_are_counted", t_the_checks_are_counted},
            {"a_run_that_is_stuck_says_so", t_a_run_that_is_stuck_says_so},
            {"trouble_of_a_pull_request_is_said", t_trouble_of_a_pull_request_is_said},
            {"an_entry_names_project_title_and_report", t_an_entry_names_project_title_and_report},
            {"an_entry_carries_its_own_run", t_an_entry_carries_its_own_run},
            {"a_report_is_read_once", t_a_report_is_read_once},
            {"an_agent_at_work_says_what_it_does", t_an_agent_at_work_says_what_it_does},
            {"without_a_clock_or_runs_nothing_is_claimed", t_without_a_clock_or_runs_nothing_is_claimed})
