#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/system/tests/posting_e2e_helpers.h"

enum { MISSED_NUM = 7, MISSED_LISTS = 3, MISSED_LIMIT_S = 21600, MISSED_EVENT_S = 172800, MISSED_ROWS = 40, MISSED_WHERE_BYTES = 4 };

static const char missed_live[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char missed_text[] = "An invented evening.";
static posting_bench missed_bench;
static posting_view_scratch missed_scratch;
static unsigned char missed_place[ROWS_TAIL_MAX];
static unsigned char missed_answer[sizeof(outcall_answered) + sizeof missed_live];
static uint64_t missed_answered;
static char missed_where[MISSED_WHERE_BYTES];

static const void *missed_state(const char *name) {
    const evplan *plan = &missed_bench.plan;
    uint32_t bytes = 0;
    return evplan_state(plan, 0, evplan_selector_named(plan, 0, name), &bytes);
}

static posting_view_facts missed_facts(void) {
    return (posting_view_facts){.posts = missed_state("editorial.posts"), .pubs = missed_state("editorial.publications"),
                                .drafting = missed_state("editorial.drafting"), .alerts = missed_state("editorial.posting_alerts"),
                                .marks = missed_state("editorial.pub_marks"), .content = missed_state("posting.content"),
                                .follow = missed_state("editorial.pub_follow"), .rules = missed_state("editorial.rules"),
                                .week_batch = missed_state("editorial.week_batch"), .schedule = missed_state("editorial.schedule"),
                                .messages = missed_state("editorial.posting_view_messages"), .owners = missed_state("editorial.setup_owners"),
                                .now_utc = POSTING_BENCH_START_UTC + (int64_t)missed_bench.tick_at_s};
}

static bool missed_in_list(ctest_t *test, const posting_view_facts *facts, uint8_t list) {
    static const rows_table *const tables[MISSED_LISTS] = {&posting_sheets_waiting_table, &posting_sheets_planned_table, &posting_sheets_not_sent_table};
    const posting_view_sheet_ask ask = {.facts = facts, .scratch = &missed_scratch, .rows = MISSED_ROWS, .list = list};
    posting_sheets_page page = {.place = missed_place, .capacity = sizeof missed_place};
    rows_place row = {0};
    rows_data data;
    CHECK(test, posting_view_collect_list(&ask, &page));
    return page.bytes > 0u && rows_data_open(&data, page.place, page.bytes, tables[list]) && rows_data_next(&data, &row);
}

static const char *missed_lists(ctest_t *test) {
    static const char letters[MISSED_LISTS + 1] = "wpn";
    const posting_view_facts facts = missed_facts();
    uint32_t used = 0u;
    memset(missed_where, 0, sizeof missed_where);
    for (uint8_t list = 0u; list < MISSED_LISTS; list++) {
        if (missed_in_list(test, &facts, list)) missed_where[used++] = letters[list];
    }
    return missed_where;
}

static void missed_open(ctest_t *test, uint8_t enabled) {
    ev_started started = {.starts = 1u};
    e2e_chan_spec chan = {.channel = 1u, .mode = 1u, .outcome_class = 2u, .service = 1u, .flags = 3u};
    missed_answered = 0u;
    CHECK(test, e2e_open(&missed_bench));
    CHECK_EQ_I64(test, posting_bench_step(&missed_bench, EV_KIND_STARTED, &started, sizeof started), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_channel(&missed_bench, &chan), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_id(&missed_bench, 1u, 1u, "-1009998887776"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&missed_bench, 1u, enabled), EVSTEP_DONE);
}

static void missed_plan(ctest_t *test, uint32_t after_s) {
    posting_bench_call call = {.num = MISSED_NUM, .rev = 1u, .person = 9u, .actor = 2u,
                               .due_utc = POSTING_BENCH_START_UTC + (int64_t)missed_bench.tick_at_s + after_s};
    CHECK_EQ_I64(test, posting_bench_schedule_post(&missed_bench, &call), EVSTEP_DONE);
}

static void missed_post(ctest_t *test) {
    e2e_post_spec post = {.num = MISSED_NUM, .channel = 1u, .mode = 1u, .text = missed_text, .event_num = 1u, .event_after_s = MISSED_EVENT_S};
    posting_bench_call call = {.num = MISSED_NUM, .rev = 1u, .person = 9u, .actor = 2u, .text = missed_text};
    CHECK_EQ_I64(test, e2e_send_draft(&missed_bench, &post), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_approve(&missed_bench, &call), EVSTEP_DONE);
    missed_plan(test, 100u);
}

static void missed_answer_call(ctest_t *test) {
    outcall_answered answer = {.status = 200u, .exchanged = 1u, .body_bytes = sizeof missed_live - 1u};
    answer.go_seq = e2e_latest_go_seq(&missed_bench, 1u);
    if (answer.go_seq == 0u || answer.go_seq == missed_answered) return;
    missed_answered = answer.go_seq;
    memcpy(missed_answer, &answer, sizeof answer);
    memcpy(missed_answer + sizeof answer, missed_live, answer.body_bytes);
    CHECK_EQ_I64(test, posting_bench_step(&missed_bench, CHANNELS_OUTCALL_ANSWERED, missed_answer, (uint32_t)sizeof answer + answer.body_bytes),
                 EVSTEP_DONE);
}

static void missed_run(ctest_t *test, uint32_t seconds) {
    for (uint32_t second = 0; second < seconds; second++) {
        CHECK_EQ_I64(test, e2e_tick_kind(&missed_bench, EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_kind(&missed_bench, CHANNELS_CLOCK_TICK, 0u), EVSTEP_DONE);
        missed_answer_call(test);
    }
}

static void missed_goes_out(ctest_t *test) {
    CHECK_EQ_STR(test, missed_lists(test), "w");
    missed_plan(test, 60u);
    CHECK_EQ_STR(test, missed_lists(test), "p");
    CHECK(test, posting_bench_restart(&missed_bench));
    missed_run(test, 30u);
    CHECK_EQ_STR(test, missed_lists(test), "p");
    missed_run(test, 60u);
    CHECK_EQ_STR(test, missed_lists(test), "");
}

static void t_missed_at_its_time_and_planned_again(ctest_t *test) {
    missed_open(test, 1u);
    missed_post(test);
    CHECK_EQ_STR(test, missed_lists(test), "p");
    CHECK_EQ_I64(test, e2e_tick_kind(&missed_bench, EDITORIAL_CLOCK_TICK, MISSED_LIMIT_S + 101u), EVSTEP_DONE);
    missed_goes_out(test);
}

static void t_refused_by_a_switch_and_planned_again(ctest_t *test) {
    missed_open(test, 0u);
    missed_post(test);
    missed_run(test, 102u);
    CHECK_EQ_I64(test, e2e_tick_kind(&missed_bench, EDITORIAL_CLOCK_TICK, MISSED_LIMIT_S), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(&missed_bench, 1u, 1u), EVSTEP_DONE);
    missed_run(test, 3u);
    missed_goes_out(test);
}

CTEST_SUITE("posting_lists_missed", {"at_its_time_and_planned_again", t_missed_at_its_time_and_planned_again},
            {"by_a_switch_and_planned_again", t_refused_by_a_switch_and_planned_again})
