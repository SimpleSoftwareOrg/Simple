#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

typedef struct sent_case {
    const char *start;
    void (*change)(ctest_t *test);
} sent_case;

static const char SENT_NOW[] = "it is being sent right now";

static void sent_zone_changes(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = 10800, .dst_offset_s = 10800};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
}

static void sent_folder_changes(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_set_image_base(approval_kit_bench(), "https://media.example.test/other"), EVSTEP_DONE);
}

static void sent_place_goes_away(ctest_t *test) {
    CHECK(test, walk_act(test, 'd'));
}

static void sent_place_changes(ctest_t *test) {
    CHECK(test, walk_act(test, 'V'));
}

static void sent_event_moves(ctest_t *test) {
    CHECK(test, walk_act(test, 'm'));
}

static void sent_event_is_renamed(ctest_t *test) {
    CHECK(test, walk_act(test, 'R'));
}

static const sent_case SENT_CASES[] = {
    {"nc", sent_zone_changes}, {"nc", sent_place_goes_away}, {"nc", sent_place_changes}, {"c", sent_zone_changes},
    {"c", sent_folder_changes}, {"c", sent_place_goes_away}, {"c", sent_event_moves}, {"c", sent_event_is_renamed},
    {"3c", sent_zone_changes}, {"4c", sent_event_moves}};

enum { SENT_COUNT = sizeof SENT_CASES / sizeof SENT_CASES[0], SENT_TELEGRAM_COUNT = SENT_COUNT - 2 };

static bool sent_waiting_says(ctest_t *test, const char *words) {
    return approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(words);
}

static bool sent_asks_for_the_old_post(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says("takes back the post that is online");
}

static void sent_open(ctest_t *test, const sent_case *item) {
    CHECK(test, walk_play(test, item->start));
    walk_pass(1u);
    item->change(test);
    walk_pass(1u);
    CHECK_EQ_U64(test, walk_now()->call.is_open, 1);
    CHECK(test, sent_waiting_says(test, "state=stale"));
}

static void sent_asks_to_wait(ctest_t *test) {
    CHECK(test, sent_waiting_says(test, "waiting: 1\n"));
    CHECK(test, approval_kit_says(" action=show "));
    CHECK(test, approval_kit_says(SENT_NOW));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    CHECK(test, !walk_act(test, 'a'));
    CHECK(test, approval_kit_says(SENT_NOW));
    CHECK(test, !walk_act(test, 'p'));
    CHECK(test, approval_kit_says(SENT_NOW));
}

static void t_nobody_is_asked_while_a_call_is_out(ctest_t *test) {
    for (size_t index = 0; index < SENT_COUNT; index++) {
        sent_open(test, &SENT_CASES[index]);
        sent_asks_to_wait(test);
        CHECK(test, walk_act(test, 'e'));
        CHECK(test, approval_kit_says("The post is being sent right now with its older text"));
        CHECK(test, !approval_kit_says("then approve."));
        sent_asks_to_wait(test);
    }
}

static void t_no_wanted_post_is_to_be_withdrawn_after_the_answer(ctest_t *test) {
    static const char *const RIGHTS[] = {"", "C"};
    static const char *const ACTS[] = {"apl", "eapl"};
    for (size_t index = 0; index < 4u * SENT_COUNT; index++) {
        sent_open(test, &SENT_CASES[index / 4u]);
        if (RIGHTS[index % 2u][0] != '\0') CHECK(test, walk_act(test, RIGHTS[index % 2u][0]));
        for (const char *act = ACTS[index / 2u % 2u]; *act != '\0'; act++) (void)walk_act(test, *act);
        walk_settle(test);
        CHECK_EQ_U64(test, walk_online(), 1);
        CHECK(test, !sent_asks_for_the_old_post(test));
    }
}

static void t_after_a_refusal_the_new_text_goes_out(ctest_t *test) {
    for (size_t index = 0; index < SENT_COUNT; index++) {
        if (SENT_CASES[index].change == sent_place_goes_away || SENT_CASES[index].change == sent_folder_changes) continue;
        sent_open(test, &SENT_CASES[index]);
        CHECK(test, walk_act(test, 'e'));
        CHECK(test, walk_act(test, 'f'));
        CHECK(test, sent_waiting_says(test, " action=approve "));
        CHECK(test, walk_act(test, 'a') && walk_act(test, 'p'));
        walk_settle(test);
        CHECK_EQ_U64(test, walk_online(), 1);
        CHECK_EQ_U64(test, walk_now()->message_count, 1);
    }
}

static void t_after_a_success_waiting_names_the_new_text(ctest_t *test) {
    for (size_t index = 0; index < SENT_COUNT; index++) {
        if (SENT_CASES[index].change == sent_place_goes_away || SENT_CASES[index].change == sent_folder_changes) continue;
        if (SENT_CASES[index].start[0] == '4') continue;
        sent_open(test, &SENT_CASES[index]);
        CHECK(test, walk_act(test, 'e'));
        CHECK(test, walk_act(test, 'l'));
        CHECK(test, sent_waiting_says(test, SENT_CASES[index].change == sent_place_changes ? " action=reject " : " action=approve "));
        CHECK(test, walk_act(test, 'a'));
    }
}

static void t_withdraw_stays_possible_and_says_what_follows(ctest_t *test) {
    static const char ANSWERS[] = {'l', 'f'};
    for (size_t index = 0; index < 2u * SENT_COUNT; index++) {
        if (SENT_CASES[index / 2u].change == sent_place_goes_away || SENT_CASES[index / 2u].change == sent_place_changes) continue;
        sent_open(test, &SENT_CASES[index / 2u]);
        CHECK(test, walk_act(test, 'w'));
        CHECK(test, approval_kit_says(SENT_NOW));
        CHECK(test, walk_act(test, ANSWERS[index % 2u]));
        walk_settle(test);
        CHECK_EQ_U64(test, walk_online(), 0);
        CHECK(test, sent_waiting_says(test, "waiting: 0\n"));
    }
}

static void t_a_lost_answer_keeps_its_own_step(ctest_t *test) {
    for (size_t index = 0; index < SENT_COUNT; index++) {
        sent_open(test, &SENT_CASES[index]);
        CHECK(test, walk_act(test, 'x'));
        CHECK(test, sent_waiting_says(test, " action=resolve "));
        CHECK(test, !approval_kit_says(SENT_NOW));
    }
}

static void t_a_restart_during_the_call_asks_for_no_approval(ctest_t *test) {
    for (size_t index = 0; index < SENT_COUNT; index++) {
        sent_open(test, &SENT_CASES[index]);
        CHECK(test, walk_act(test, 'S'));
        for (uint32_t seconds = 0; seconds < 90u; seconds++) {
            CHECK(test, sent_waiting_says(test, "state=stale"));
            CHECK(test, !approval_kit_says(" action=approve ") && !approval_kit_says(" action=edit "));
            walk_pass(1u);
        }
        CHECK(test, sent_waiting_says(test, " action=resolve "));
    }
}

static const e2e_answer_spec SENT_PUT_OFF[] = {
    {.status = 429, .exchanged = 1, .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":600}}"},
    {.status = 401, .exchanged = 1, .body = "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}"},
    {.outcome = OUTCALL_OUTCOME_UNREACHABLE},
    {.status = 429, .exchanged = 1, .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":600}}"}};

enum { SENT_PUT_OFFS = sizeof SENT_PUT_OFF / sizeof SENT_PUT_OFF[0] };

static void sent_put_off(ctest_t *test, size_t answer) {
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &SENT_PUT_OFF[answer]), EVSTEP_DONE);
    walk_now()->call.is_open = 0;
    if (answer + 1u == SENT_PUT_OFFS) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), walk_now()->channel, 0), EVSTEP_DONE);
    walk_pass(1u);
}

static void sent_new_text_goes_on(ctest_t *test) {
    CHECK(test, walk_act(test, 'e'));
    CHECK(test, sent_waiting_says(test, "state=draft"));
    CHECK(test, !approval_kit_says(SENT_NOW));
}

static void t_a_send_the_channel_put_off_is_not_waited_for(ctest_t *test) {
    for (size_t index = 0; index < SENT_PUT_OFFS * SENT_TELEGRAM_COUNT; index++) {
        const sent_case *item = &SENT_CASES[index / SENT_PUT_OFFS];
        sent_open(test, item);
        sent_put_off(test, index % SENT_PUT_OFFS);
        CHECK(test, sent_waiting_says(test, "state=stale"));
        CHECK(test, !approval_kit_says(SENT_NOW));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(" kind=approval_lost "));
        sent_new_text_goes_on(test);
        if (item->change == sent_place_goes_away || item->change == sent_folder_changes) continue;
        CHECK(test, walk_act(test, 'a') && walk_act(test, 'p'));
    }
}

static void t_a_channel_worked_by_hand_still_waits_for_the_answer(ctest_t *test) {
    sent_open(test, &SENT_CASES[0]);
    CHECK(test, walk_act(test, 'I'));
    sent_asks_to_wait(test);
}

static void t_an_approval_already_asked_for_is_refused(ctest_t *test) {
    editorial_approve_wanted wanted = {.person = APPROVAL_KIT_PERSON, .actor = POSTS_ACTOR_PERSON};
    static posting_content_approval found;
    uint32_t approved = 0;
    sent_open(test, &SENT_CASES[0]);
    CHECK(test, walk_act(test, 'e'));
    approved = approval_kit_count(EDITORIAL_POST_APPROVED);
    CHECK(test, posting_content_approval_of(posting_bench_content(approval_kit_bench()), approval_kit_post()->post_id, &found));
    memcpy(wanted.post_id, approval_kit_post()->post_id, sizeof wanted.post_id);
    memcpy(wanted.content_hash, found.hash, sizeof wanted.content_hash);
    wanted.revision = found.revision;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_APPROVE_WANTED, &wanted, sizeof wanted), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), approved);
    CHECK(test, sent_waiting_says(test, "state=draft"));
    CHECK(test, walk_act(test, 'f'));
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_APPROVE_WANTED, &wanted, sizeof wanted), EVSTEP_DONE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), approved + 1u);
}

static void t_after_a_pause_only_the_new_text_goes_out(ctest_t *test) {
    sent_open(test, &SENT_CASES[0]);
    sent_put_off(test, 0);
    CHECK(test, walk_act(test, 'e') && walk_act(test, 'a') && walk_act(test, 'p'));
    walk_settle(test);
    CHECK_EQ_U64(test, walk_online(), 1);
    CHECK_EQ_U64(test, walk_now()->message_count, 1);
    CHECK_EQ_U64(test, walk_now()->messages[0].text, walk_now()->draft_text);
}

static void t_edit_says_that_the_post_is_on_its_way(ctest_t *test) {
    static const char *const STARTS[] = {"c", "3c", "4c"};
    for (size_t index = 0u; index < sizeof STARTS / sizeof STARTS[0]; index++) {
        CHECK(test, walk_play(test, STARTS[index]));
        CHECK(test, !walk_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Another\""));
        CHECK(test, approval_kit_says("Not changed: this post is being sent right now, and the channel has not answered yet. Wait a minute,"
                                      " then call show: it says where the post stands."));
        CHECK(test, !approval_kit_says("call withdraw"));
    }
}

CTEST_SUITE("posting_being_sent",
            {"edit_says_that_the_post_is_on_its_way", t_edit_says_that_the_post_is_on_its_way},
            {"nobody_is_asked_while_a_call_is_out", t_nobody_is_asked_while_a_call_is_out},
            {"no_wanted_post_is_to_be_withdrawn_after_the_answer", t_no_wanted_post_is_to_be_withdrawn_after_the_answer},
            {"after_a_refusal_the_new_text_goes_out", t_after_a_refusal_the_new_text_goes_out},
            {"after_a_success_waiting_names_the_new_text", t_after_a_success_waiting_names_the_new_text},
            {"withdraw_stays_possible_and_says_what_follows", t_withdraw_stays_possible_and_says_what_follows},
            {"a_lost_answer_keeps_its_own_step", t_a_lost_answer_keeps_its_own_step},
            {"a_restart_during_the_call_asks_for_no_approval", t_a_restart_during_the_call_asks_for_no_approval},
            {"a_send_the_channel_put_off_is_not_waited_for", t_a_send_the_channel_put_off_is_not_waited_for},
            {"a_channel_worked_by_hand_still_waits_for_the_answer", t_a_channel_worked_by_hand_still_waits_for_the_answer},
            {"an_approval_already_asked_for_is_refused", t_an_approval_already_asked_for_is_refused},
            {"after_a_pause_only_the_new_text_goes_out", t_after_a_pause_only_the_new_text_goes_out})
