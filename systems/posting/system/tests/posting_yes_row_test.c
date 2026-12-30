#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/editorial/yes_sheet/yes_sheet.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_sheet_kit.h"

enum {
    YES_SYS_POST_HEX_BYTES = EDITORIAL_ID_BYTES * 2,
    YES_SYS_LIST_ROWS = 40,
    YES_SYS_PERSON = APPROVAL_KIT_PERSON,
    YES_SYS_OTHER_PERSON = 21
};

static const char YES_SYS_POST_HEX[] = "10000000000000000000000000000029";

typedef struct yes_sys_page {
    char state[32];
    char yes[16];
    char person[16];
    char moment[32];
    char why[128];
    bool has_approval;
} yes_sys_page;

typedef struct yes_sys_wait {
    uint32_t bytes;
    bool whole;
} yes_sys_wait;

typedef struct yes_sys_expected {
    const char *state;
    const char *yes;
    const char *person;
    const char *moment;
    const char *why;
} yes_sys_expected;

static posting_view_scratch yes_sys_scratch;
static unsigned char yes_sys_place[ROWS_TAIL_MAX];
static unsigned char yes_sys_wait_bytes[ROWS_TAIL_MAX];
static const posting_sheets_viewer *yes_sys_wait_viewer;
static yes_sys_wait yes_sys_wait_result;
static yes_sys_page yes_sys_page_shown;

static const void *yes_sys_state(const char *name) {
    posting_bench *bench = approval_kit_bench();
    uint32_t bytes = 0u;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, name), &bytes);
}

static posting_view_facts yes_sys_facts(void) {
    posting_bench *bench = approval_kit_bench();
    return (posting_view_facts){.posts = posting_bench_posts(bench), .pubs = posting_bench_pubs(bench),
                                .drafting = posting_bench_drafting(bench), .alerts = posting_bench_alerts(bench),
                                .marks = posting_bench_marks(bench), .content = posting_bench_content(bench),
                                .follow = yes_sys_state("editorial.pub_follow"), .rules = posting_bench_rules(bench),
                                .week_batch = yes_sys_state("editorial.week_batch"), .schedule = posting_bench_schedule(bench),
                                .messages = posting_bench_view_messages(bench), .owners = yes_sys_state("editorial.setup_owners"),
                                .now_utc = POSTING_BENCH_START_UTC + (int64_t)bench->tick_at_s};
}

static posting_sheets_viewer yes_sys_viewer(const posting_view_facts *facts) {
    const change_held_facts held = {.alerts = facts->alerts, .follow = facts->follow, .channels = facts->pubs->channels,
                                    .now_utc = facts->now_utc};
    return (posting_sheets_viewer){.access = yes_sys_state("editorial.posting_access"), .person = APPROVAL_KIT_PERSON,
                                   .names = facts->drafting,
                                   .goes = {.content = facts->content, .keys_gone = goes_out_keys_gone(facts->alerts),
                                            .held = held, .rules = facts->rules, .refuses = rules_refuse_text}};
}

static void yes_sys_copy(char *dest, size_t room, core_str_t cell) {
    (void)snprintf(dest, room, "%.*s", (int)cell.len, cell.ptr == NULL ? "" : cell.ptr);
}

static core_str_t yes_sys_name(uint32_t person) {
    static char name[16];
    (void)snprintf(name, sizeof name, "Person %u", (unsigned)person);
    return core_str_from_cstr(name);
}

static bool yes_sys_first(rows_data *data, uint32_t bytes, const rows_table *table, rows_place *place) {
    *place = (rows_place){0};
    return rows_data_open(data, yes_sys_place, bytes, table) && rows_data_next(data, place);
}

static void yes_sys_read_state(ctest_t *test, const posting_view_facts *facts, yes_sys_page *page) {
    const posting_sheets_viewer viewer = yes_sys_viewer(facts);
    posting_sheets_page sheet = {.viewer = &viewer, .place = yes_sys_place, .capacity = sizeof yes_sys_place};
    const posting_view_sheet_ask ask = {.facts = facts, .scratch = &yes_sys_scratch, .item = core_str_from_cstr(YES_SYS_POST_HEX),
                                        .rows = YES_SYS_LIST_ROWS};
    char digits[ROWS_DIGITS_BYTES];
    rows_data data;
    rows_place place;
    CHECK(test, posting_view_collect_post(&ask, &sheet));
    CHECK(test, yes_sys_first(&data, sheet.bytes, &posting_sheets_whole_table, &place));
    yes_sys_copy(page->state, sizeof page->state, rows_data_text(&data, place, core_str_from_cstr("state"), digits));
}

static void yes_sys_read_page(ctest_t *test, yes_sys_page *page) {
    static posting_view_facts facts;
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    const posts_state *posts = posting_bench_posts(approval_kit_bench());
    char digits[ROWS_DIGITS_BYTES];
    uint32_t bytes = 0u;
    rows_data data;
    rows_place place;
    facts = yes_sys_facts();
    *page = (yes_sys_page){0};
    yes_sys_read_state(test, &facts, page);
    CHECK(test, yes_sheet_parse_id(core_str_from_cstr(YES_SYS_POST_HEX), post_id));
    const yes_rows_ask ask = {.posts = posts, .content = posting_bench_content(approval_kit_bench()), .post_id = post_id,
                              .person_name = yes_sys_name(yes_rows_person_of(posts, post_id)), .now_utc = POSTING_BENCH_START_UTC};
    CHECK(test, yes_sheet_collect(&ask, yes_sys_place, sizeof yes_sys_place, &bytes));
    page->has_approval = yes_sys_first(&data, bytes, &yes_sheet_table, &place);
    if (!page->has_approval) return;
    yes_sys_copy(page->yes, sizeof page->yes, rows_data_text(&data, place, core_str_from_cstr("yes"), digits));
    yes_sys_copy(page->person, sizeof page->person, rows_data_text(&data, place, core_str_from_cstr("person"), digits));
    yes_sys_copy(page->moment, sizeof page->moment, rows_data_text(&data, place, core_str_from_cstr("yes_at"), digits));
    yes_sys_copy(page->why, sizeof page->why, rows_data_text(&data, place, core_str_from_cstr("why"), digits));
}

static void yes_sys_open_draft(ctest_t *test) {
    approval_kit_open(test, 1u, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    approval_kit_draft(test, 1u);
}

static void yes_sys_to_state(ctest_t *test, uint32_t state) {
    const posting_bench_call plan = {.num = APPROVAL_KIT_EVENT, .rev = 1u, .actor = EDITORIAL_ORIGIN_SYSTEM,
                                     .due_utc = APPROVAL_KIT_START - 1800};
    const posting_bench_call stale = {.num = APPROVAL_KIT_EVENT, .rev = 1u, .actor = EDITORIAL_ORIGIN_SYSTEM,
                                      .reason = EDITORIAL_STALE_RULE_CHANGED};
    if (state == EDITORIAL_POST_SCHEDULED_STATE) CHECK_EQ_I64(test, posting_bench_schedule_post(approval_kit_bench(), &plan), EVSTEP_DONE);
    else if (state == EDITORIAL_POST_STALE_STATE) CHECK_EQ_I64(test, posting_bench_stale(approval_kit_bench(), &stale), EVSTEP_DONE);
    else if (state == EDITORIAL_POST_REJECTED_STATE) CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ""));
    else if (state == EDITORIAL_POST_WITHDRAWN_STATE) CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
}

static void yes_sys_move_event(ctest_t *test) {
    approval_kit_event(test, APPROVAL_KIT_START + 3600, 1u);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1u), EVSTEP_DONE);
}

static void yes_sys_fill_waiting(rows *builder, const void *subject) {
    posting_sheets_fill_list(builder, subject, yes_sys_wait_viewer, POSTING_SHEETS_WAITING);
}

static void yes_sys_visit_waiting(const posting_page_wait_source *source, const void *user) {
    const rows_reply reply = {.fill = yes_sys_fill_waiting, .subject = source};
    (void)user;
    yes_sys_wait_result.whole = rows_collect(&reply, yes_sys_wait_bytes, sizeof yes_sys_wait_bytes, &yes_sys_wait_result.bytes);
}

static bool yes_sys_waiting_state(char state[32]) {
    const posting_view_facts facts = yes_sys_facts();
    const posting_sheets_viewer viewer = yes_sys_viewer(&facts);
    const posting_view_waiting_ask ask = {.visit = yes_sys_visit_waiting, .rows = YES_SYS_LIST_ROWS};
    rows_data data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    yes_sys_wait_result = (yes_sys_wait){0};
    yes_sys_wait_viewer = &viewer;
    posting_view_visit_waiting(&facts, &yes_sys_scratch, &ask);
    state[0] = '\0';
    if (!yes_sys_wait_result.whole || !rows_data_open(&data, yes_sys_wait_bytes, yes_sys_wait_result.bytes, &posting_sheets_list_table)) return false;
    while (rows_data_next(&data, &place)) {
        const core_str_t number = rows_data_text(&data, place, core_str_from_cstr("id"), digits);
        if (number.len != YES_SYS_POST_HEX_BYTES || memcmp(number.ptr, YES_SYS_POST_HEX, YES_SYS_POST_HEX_BYTES) != 0) continue;
        yes_sys_copy(state, 32u, rows_data_text(&data, place, core_str_from_cstr("state"), digits));
        return true;
    }
    return false;
}

static void yes_sys_expect_page(ctest_t *test, const yes_sys_expected *expected) {
    yes_sys_read_page(test, &yes_sys_page_shown);
    CHECK(test, yes_sys_page_shown.has_approval);
    CHECK_EQ_STR(test, yes_sys_page_shown.state, expected->state);
    CHECK_EQ_STR(test, yes_sys_page_shown.yes, expected->yes);
    CHECK_EQ_STR(test, yes_sys_page_shown.person, expected->person);
    CHECK_EQ_STR(test, yes_sys_page_shown.moment, expected->moment);
    CHECK_EQ_STR(test, yes_sys_page_shown.why, expected->why);
}

static void t_yes_row_draft_is_none(ctest_t *test) {
    yes_sys_open_draft(test);
    yes_sys_expect_page(test, &(yes_sys_expected){"needs_a_yes", "none", "", "", ""});
}

static void t_yes_row_approve_counts_with_person_and_moment(ctest_t *test) {
    yes_sys_open_draft(test);
    CHECK(test, approval_kit_approve(test));
    yes_sys_expect_page(test, &(yes_sys_expected){"no_time_yet", "counts", "Person 20", "1800000000", ""});
}

static void t_yes_row_moved_event_ends_with_clause(ctest_t *test) {
    yes_sys_open_draft(test);
    CHECK(test, approval_kit_approve(test));
    yes_sys_to_state(test, EDITORIAL_POST_SCHEDULED_STATE);
    yes_sys_expect_page(test, &(yes_sys_expected){"planned", "counts", "Person 20", "1800000000", ""});
    yes_sys_move_event(test);
    yes_sys_expect_page(test, &(yes_sys_expected){"needs_a_new_yes", "ended", "Person 20", "1800000000", "event_changed"});
}

static void t_yes_row_approved_again_after_a_lost_plan_lacks_a_time(ctest_t *test) {
    char state[32];
    t_yes_row_moved_event_ends_with_clause(test);
    CHECK(test, yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "needs_a_new_yes");
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Another invented text\""));
    yes_sys_expect_page(test, &(yes_sys_expected){"needs_a_yes", "none", "", "", ""});
    CHECK(test, yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "needs_a_yes");
    CHECK(test, approval_kit_approve(test));
    yes_sys_read_page(test, &yes_sys_page_shown);
    CHECK_EQ_STR(test, yes_sys_page_shown.state, "no_time_yet");
    CHECK_EQ_STR(test, yes_sys_page_shown.yes, "counts");
    CHECK(test, yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "no_time_yet");
}

static void t_yes_row_new_text_is_none_again(ctest_t *test) {
    yes_sys_open_draft(test);
    CHECK(test, approval_kit_approve(test));
    yes_sys_move_event(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Another invented text\""));
    yes_sys_expect_page(test, &(yes_sys_expected){"needs_a_yes", "none", "", "", ""});
}

static void t_yes_row_approve_again_by_another_person(ctest_t *test) {
    const posting_bench_call again = {.num = APPROVAL_KIT_EVENT, .rev = 2u, .person = YES_SYS_OTHER_PERSON,
                                      .actor = EDITORIAL_ORIGIN_PERSON};
    yes_sys_open_draft(test);
    CHECK(test, approval_kit_approve(test));
    yes_sys_move_event(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Another invented text\""));
    CHECK_EQ_I64(test, posting_bench_approve(approval_kit_bench(), &again), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 2u);
    yes_sys_expect_page(test, &(yes_sys_expected){"no_time_yet", "counts", "Person 21", "1800000001", ""});
}

static void t_yes_row_live_after_event_over_counts(ctest_t *test) {
    static const char live[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
    const posting_bench_call plan = {.num = APPROVAL_KIT_EVENT, .rev = 1u, .actor = EDITORIAL_ORIGIN_SYSTEM,
                                     .due_utc = POSTING_BENCH_START_UTC + 50};
    yes_sys_open_draft(test);
    CHECK(test, approval_kit_approve(test));
    CHECK_EQ_I64(test, posting_bench_schedule_post(approval_kit_bench(), &plan), EVSTEP_DONE);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, live);
    approval_kit_event(test, APPROVAL_KIT_START, 2u);
    yes_sys_expect_page(test, &(yes_sys_expected){"posted", "counts", "Person 20", "1800000000", ""});
}

static void t_yes_list_draft_stands_there(ctest_t *test) {
    char state[32];
    yes_sys_open_draft(test);
    CHECK(test, yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "needs_a_yes");
}

static void t_yes_list_approval_that_never_arrives_leaves_it(ctest_t *test) {
    char state[32];
    yes_sys_open_draft(test);
    (void)approval_kit_post_tool(test, POSTING_TOOL_APPROVE, ",\"content_hash\":\"0000000000000000000000000000000000000000000000000000000000000000\"");
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0u);
    CHECK(test, yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "needs_a_yes");
}

static void t_yes_list_approved_is_not_needs_a_yes(ctest_t *test) {
    char state[32];
    yes_sys_open_draft(test);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "no_time_yet");
}

static void t_yes_list_moved_event_returns_it(ctest_t *test) {
    char state[32];
    yes_sys_open_draft(test);
    CHECK(test, approval_kit_approve(test));
    yes_sys_move_event(test);
    CHECK(test, yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "text_is_old");
}

static void t_yes_list_new_text_returns_it(ctest_t *test) {
    char state[32];
    yes_sys_open_draft(test);
    CHECK(test, approval_kit_approve(test));
    yes_sys_move_event(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Another invented text\""));
    CHECK(test, yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "needs_a_yes");
}

static void t_yes_list_event_begun_is_not_there(ctest_t *test) {
    char state[32];
    yes_sys_open_draft(test);
    approval_kit_event(test, POSTING_BENCH_START_UTC - 3600, 1u);
    CHECK(test, !yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "");
}

static void t_yes_list_event_over_is_not_there(ctest_t *test) {
    char state[32];
    yes_sys_open_draft(test);
    approval_kit_event(test, POSTING_BENCH_START_UTC - 3600, 2u);
    CHECK(test, !yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "");
}

static void t_yes_list_rejected_is_not_there(ctest_t *test) {
    char state[32];
    yes_sys_open_draft(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_REJECT, ""));
    CHECK(test, !yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "");
}

static void t_yes_list_withdrawn_is_not_there(ctest_t *test) {
    char state[32];
    yes_sys_open_draft(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, !yes_sys_waiting_state(state));
    CHECK_EQ_STR(test, state, "");
}

CTEST_SUITE("posting_yes_row",
            {"draft_is_none", t_yes_row_draft_is_none},
            {"approve_counts_with_person_and_moment", t_yes_row_approve_counts_with_person_and_moment},
            {"moved_event_ends_with_clause", t_yes_row_moved_event_ends_with_clause},
            {"approved_again_after_a_lost_plan_lacks_a_time", t_yes_row_approved_again_after_a_lost_plan_lacks_a_time},
            {"new_text_is_none_again", t_yes_row_new_text_is_none_again},
            {"approve_again_by_another_person", t_yes_row_approve_again_by_another_person},
            {"live_after_event_over_counts", t_yes_row_live_after_event_over_counts},
            {"list_draft_stands_there", t_yes_list_draft_stands_there},
            {"list_approval_that_never_arrives_leaves_it", t_yes_list_approval_that_never_arrives_leaves_it},
            {"list_approved_is_not_needs_a_yes", t_yes_list_approved_is_not_needs_a_yes},
            {"list_moved_event_returns_it", t_yes_list_moved_event_returns_it},
            {"list_new_text_returns_it", t_yes_list_new_text_returns_it},
            {"list_event_begun_is_not_there", t_yes_list_event_begun_is_not_there},
            {"list_event_over_is_not_there", t_yes_list_event_over_is_not_there},
            {"list_rejected_is_not_there", t_yes_list_rejected_is_not_there},
            {"list_withdrawn_is_not_there", t_yes_list_withdrawn_is_not_there})
