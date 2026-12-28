#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

enum { ASK_UNC_EVENT_S = 216000, ASK_UNC_DUE = POSTING_ASK_BENCH_START_UTC - 600 };

static const char ASK_UNC_PUB[] = "\"pub_id\":\"30000000000000000000000000000001\"";
static const char ASK_UNC_POST[] = "\"post_id\":\"10000000000000000000000000000001\"";

static posting_ask_bench ask_unc_bench;
static char ask_unc_args[400];
static char ask_unc_words[4097];

static posting_ask_bench_pub_spec ask_unc_pub(uint8_t state) {
    return (posting_ask_bench_pub_spec){.due_utc = ASK_UNC_DUE, .num = 1u, .post = 1u, .revision = 1u, .channel = 1u,
                                        .state = state, .reason = EDITORIAL_WAIT_UNKNOWN, .mode = EDITORIAL_MODE_API};
}

static void ask_unc_channel(uint16_t flags) {
    posting_content_channel *slot = &posting_ask_bench_content()->channels[0];
    slot->has_desc = 1u;
    slot->desc.channel = 1u;
    slot->desc.service = CHANNELS_SERVICE_BOT;
    slot->desc.mode = EDITORIAL_MODE_API;
    slot->desc.flags = flags;
}

static void ask_unc_setup(ctest_t *test, const posting_ask_bench_pub_spec *pub) {
    posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u, .text = "Blue Party",
                                        .start_utc = POSTING_ASK_BENCH_START_UTC + ASK_UNC_EVENT_S};
    CHECK(test, posting_ask_bench_open(&ask_unc_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_unc_bench, 5, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ask_unc_bench, 5, 1), EVTEST_OK);
    CHECK(test, posting_ask_bench_seed_post(&spec, NULL));
    CHECK(test, posting_ask_bench_mark_approved(0u));
    CHECK(test, posting_ask_bench_seed_pub(pub));
}

static uint8_t ask_unc_call(ctest_t *test, uint16_t tool, const char *subject, const char *more) {
    posting_ask_bench_call call = {.tool = tool, .caller = CALL_CALLER_PERSON, .person = 5u, .args = ask_unc_args};
    editorial_posting_answered answer = {0};
    (void)snprintf(ask_unc_args, sizeof ask_unc_args, "{%s%s}", subject, more);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_unc_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_unc_bench, &answer));
    CHECK(test, posting_ask_bench_words(&ask_unc_bench, ask_unc_words, sizeof ask_unc_words));
    return answer.outcome == POSTING_OUTCOME_OK ? 0u : answer.reason;
}

static uint32_t ask_unc_sends(void) {
    return posting_ask_bench_count(&ask_unc_bench, EDITORIAL_PUB_DUE_WANTED) +
           posting_ask_bench_count(&ask_unc_bench, EDITORIAL_SCHEDULE_WANTED) +
           posting_ask_bench_count(&ask_unc_bench, EDITORIAL_EDIT_WANTED) +
           posting_ask_bench_count(&ask_unc_bench, EDITORIAL_APPROVE_WANTED);
}

static const char *ask_unc_why_not(uint8_t state) {
    if (state == EDITORIAL_PUB_UNKNOWN_STATE) return "still looking";
    if (state == EDITORIAL_PUB_LIVE_STATE) return "it is known that this post is online, or somebody settled it already. If its message is gone";
    if (state == EDITORIAL_PUB_WAITS_PERSON_STATE) return "this publication waits for a person, and `resolve` does not settle it";
    return state == EDITORIAL_PUB_DUE_STATE || state == EDITORIAL_PUB_IN_FLIGHT_STATE ? "it is not known yet how" : "it is known how";
}

static bool ask_unc_ends_it_or_says_where_to_look(uint8_t state) {
    const bool is_known = strcmp(ask_unc_why_not(state), "it is known how") == 0;
    const bool ends_it = strstr(ask_unc_words, "Nothing is left to do for it.") != NULL;
    const bool is_waiting = strstr(ask_unc_words, "`waiting` names the step.") != NULL;
    if (ends_it != is_known || is_waiting != (state == EDITORIAL_PUB_WAITS_PERSON_STATE)) return false;
    return (strstr(ask_unc_words, "How to check: ") == NULL) == (is_known || is_waiting);
}

static void t_ask_unc_only_an_unclear_one_can_be_settled(ctest_t *test) {
    static const char *const OUTCOMES[] = {"", ",\"outcome\":\"online\"", ",\"outcome\":\"send_again\"",
                                           ",\"outcome\":\"not_online\""};
    for (uint8_t state = EDITORIAL_PUB_DUE_STATE; state <= EDITORIAL_PUB_WAITS_PERSON_STATE; state++) {
        posting_ask_bench_pub_spec pub = ask_unc_pub(state);
        pub.reason = EDITORIAL_WAIT_CHALLENGE;
        ask_unc_setup(test, &pub);
        for (size_t index = 0; index < 4u; index++) {
            CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_RESOLVE, ASK_UNC_PUB, OUTCOMES[index]),
                         POSTING_REASON_BAD_TRANSITION);
            CHECK_EQ_U64(test, evtest_output_count(&ask_unc_bench.kit.bench) > 0, 1);
            CHECK(test, strstr(ask_unc_words, ask_unc_why_not(state)) != NULL);
            CHECK(test, ask_unc_ends_it_or_says_where_to_look(state));
        }
    }
}

static void t_ask_unc_one_that_waits_for_a_step_is_not_called_settled(ctest_t *test) {
    static const uint8_t STEPS[] = {EDITORIAL_WAIT_MANUAL, EDITORIAL_WAIT_CHALLENGE, EDITORIAL_WAIT_AUTH_FAILED, EDITORIAL_WAIT_DESK_CONTENT};
    for (size_t index = 0; index < sizeof STEPS; index++) {
        posting_ask_bench_pub_spec pub = ask_unc_pub(EDITORIAL_PUB_WAITS_PERSON_STATE);
        pub.reason = STEPS[index];
        ask_unc_setup(test, &pub);
        CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_RESOLVE, ASK_UNC_PUB, ",\"outcome\":\"online\""), POSTING_REASON_BAD_TRANSITION);
        CHECK(test, strstr(ask_unc_words, ask_unc_why_not(EDITORIAL_PUB_WAITS_PERSON_STATE)) != NULL);
        CHECK(test, ask_unc_ends_it_or_says_where_to_look(EDITORIAL_PUB_WAITS_PERSON_STATE));
    }
}

static void t_ask_unc_a_desk_run_is_never_repeated(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_unc_pub(EDITORIAL_PUB_UNKNOWN_STATE);
    pub.mode = EDITORIAL_MODE_DESK;
    ask_unc_setup(test, &pub);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_RESOLVE, ASK_UNC_PUB, ",\"outcome\":\"send_again\""),
                 POSTING_REASON_BAD_TRANSITION);
    CHECK(test, strstr(ask_unc_words, "a desk run is not repeated") != NULL);
    CHECK_EQ_U64(test, ask_unc_sends(), 0);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_RESOLVE, ASK_UNC_PUB, ",\"outcome\":\"online\""), 0);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_RESOLVE, ASK_UNC_PUB, ",\"outcome\":\"not_online\""), 0);
}

static void t_ask_unc_an_edit_is_never_sent_as_a_post(ctest_t *test) {
    posting_ask_bench_pub_spec old = ask_unc_pub(EDITORIAL_PUB_LIVE_STATE);
    posting_ask_bench_pub_spec edit = ask_unc_pub(EDITORIAL_PUB_WAITS_PERSON_STATE);
    editorial_pub_live_report report;
    old.num = 2u;
    old.remote_id = "-77:42";
    edit.revision = 2u;
    edit.due_utc = 0;
    ask_unc_setup(test, &edit);
    CHECK(test, posting_ask_bench_seed_pub(&old));
    posting_ask_bench_posts()->entries[0].revision = 2u;
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_RESOLVE, ASK_UNC_PUB, ",\"outcome\":\"send_again\""),
                 POSTING_REASON_BAD_TRANSITION);
    CHECK(test, strstr(ask_unc_words, "a second sending would be a second message") != NULL);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_RESOLVE, ASK_UNC_PUB, ",\"outcome\":\"online\""), 0);
    CHECK(test, posting_ask_bench_payload(&ask_unc_bench, EDITORIAL_PUB_LIVE_REPORT, &report, sizeof report));
    CHECK_EQ_U64(test, report.remote_id_bytes, 6);
}

static void t_ask_unc_a_withdrawn_or_newer_post_is_not_sent_again(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_unc_pub(EDITORIAL_PUB_WAITS_PERSON_STATE);
    ask_unc_setup(test, &pub);
    posting_ask_bench_posts()->entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_RESOLVE, ASK_UNC_PUB, ",\"outcome\":\"send_again\""),
                 POSTING_REASON_BAD_TRANSITION);
    CHECK(test, strstr(ask_unc_words, "this post was withdrawn") != NULL);
    ask_unc_setup(test, &pub);
    posting_ask_bench_posts()->entries[0].revision = 2u;
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_RESOLVE, ASK_UNC_PUB, ",\"outcome\":\"send_again\""),
                 POSTING_REASON_BAD_TRANSITION);
    CHECK(test, strstr(ask_unc_words, "written anew since") != NULL);
    CHECK_EQ_U64(test, ask_unc_sends(), 0);
}

static void t_ask_unc_edit_waits_until_it_is_settled(ctest_t *test) {
    static const uint8_t STATES[] = {EDITORIAL_PUB_UNKNOWN_STATE, EDITORIAL_PUB_WAITS_PERSON_STATE};
    for (size_t index = 0; index < 2u; index++) {
        posting_ask_bench_pub_spec pub = ask_unc_pub(STATES[index]);
        ask_unc_setup(test, &pub);
        posting_ask_bench_posts()->entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
        CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_EDIT, ASK_UNC_POST, ",\"text\":\"Better\""), POSTING_REASON_UNCLEAR);
        CHECK(test, strncmp(ask_unc_words, "Not changed: this post may already be online", 44) == 0);
        const bool is_looking = STATES[index] == EDITORIAL_PUB_UNKNOWN_STATE;
        CHECK(test, (strstr(ask_unc_words, "Simple is still looking whether it is online") != NULL) == is_looking);
        CHECK(test, (strstr(ask_unc_words, "call resolve with pub_id=30000000000000000000000000000001") != NULL) == !is_looking);
        CHECK_EQ_U64(test, ask_unc_sends(), 0);
    }
}

static void t_ask_unc_another_revision_waits_until_it_is_settled(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_unc_pub(EDITORIAL_PUB_WAITS_PERSON_STATE);
    ask_unc_setup(test, &pub);
    posting_ask_bench_posts()->entries[0].revision = 2u;
    posting_ask_bench_content()->posts[0].revision = 2u;
    CHECK(test, posting_ask_bench_mark_approved(0u));
    CHECK(test, ask_unc_call(test, POSTING_TOOL_SCHEDULE, ASK_UNC_POST, ",\"at\":\"now\"") != 0);
    CHECK(test, strncmp(ask_unc_words, "Not planned: this post may already be online", 44) == 0);
    CHECK(test, strstr(ask_unc_words, "call resolve with pub_id=30000000000000000000000000000001") != NULL);
    CHECK_EQ_U64(test, ask_unc_sends(), 0);
}

static void t_ask_unc_withdraw_asks_for_the_look(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_unc_pub(EDITORIAL_PUB_WAITS_PERSON_STATE);
    ask_unc_setup(test, &pub);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_WITHDRAW, ASK_UNC_POST, ""), 0);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_unc_bench, EDITORIAL_WITHDRAW_WANTED), 1);
    CHECK(test, strncmp(ask_unc_words, "Look at the channel: this post may already be online", 52) == 0);
    pub.state = EDITORIAL_PUB_LIVE_STATE;
    ask_unc_setup(test, &pub);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_WITHDRAW, ASK_UNC_POST, ""), 0);
    CHECK(test, strstr(ask_unc_words, "Simple has deleted nothing: it cannot delete posts on this channel.") != NULL);
    ask_unc_setup(test, &pub);
    ask_unc_channel(EDITORIAL_CHAN_CAN_DELETE);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_WITHDRAW, ASK_UNC_POST, ""), 0);
    CHECK_EQ_STR(test, ask_unc_words, "Simple has deleted nothing: the number of this message is not known. Delete the message there by hand, then call"
                                      " resolve with pub_id=30000000000000000000000000000001 and outcome \"not_online\". Until then the message counts"
                                      " as online.");
    pub.remote_id = "42";
    ask_unc_setup(test, &pub);
    ask_unc_channel(EDITORIAL_CHAN_CAN_DELETE);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_WITHDRAW, ASK_UNC_POST, ""), 0);
    CHECK_EQ_STR(test, ask_unc_words, "");
}

static void ask_unc_lose_the_deletion(ctest_t *test, uint8_t pub_state) {
    posting_ask_bench_pub_spec pub = ask_unc_pub(pub_state);
    pub_follow_state *follow = posting_ask_bench_follow();
    ask_unc_setup(test, &pub);
    posting_ask_bench_posts()->entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    memcpy(follow->actions[0].pub_id, posting_ask_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    follow->actions[0].channel = 1u;
    follow->actions[0].operation = CHANNELS_OP_DELETE;
    follow->actions[0].status = PUB_FOLLOW_STATUS_UNKNOWN;
    follow->action_count = 1u;
}

static void ask_unc_withdraw_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_WITHDRAW, ASK_UNC_POST, ""), POSTING_REASON_BAD_TRANSITION);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_unc_bench, EDITORIAL_PUB_FOLLOW_OP), 0);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_unc_bench, EDITORIAL_PUB_FOLLOW_CLOSED), 0);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_unc_bench, EDITORIAL_WITHDRAW_WANTED), 0);
    CHECK(test, strstr(ask_unc_words, "Simple has deleted nothing") != NULL && strstr(ask_unc_words, "by hand") != NULL);
    CHECK(test, strstr(ask_unc_words, "call resolve with pub_id=3000000000000000000000000000000") != NULL);
    CHECK(test, strstr(ask_unc_words, " and outcome \"not_online\". Until then the message counts as online.") != NULL);
}

static void t_ask_unc_a_lost_deletion_stops_an_edit_until_it_is_closed(ctest_t *test) {
    pub_follow_state *follow = posting_ask_bench_follow();
    ask_unc_lose_the_deletion(test, EDITORIAL_PUB_LIVE_STATE);
    ask_unc_channel(EDITORIAL_CHAN_CAN_DELETE);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_EDIT, ASK_UNC_POST, ",\"text\":\"Better\""), POSTING_REASON_UNCLEAR);
    CHECK(test, strstr(ask_unc_words, "Until then the message counts as online. After that, edit it.") != NULL);
    CHECK_EQ_U64(test, ask_unc_sends(), 0);
    ask_unc_withdraw_is_refused(test);
    memcpy(follow->marks[0].pub_id, follow->actions[0].pub_id, EDITORIAL_ID_BYTES);
    follow->marks[0].channel = 1u;
    follow->marks[0].used = 1u;
    follow->mark_count = 1u;
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_EDIT, ASK_UNC_POST, ",\"text\":\"Better\""), 0);
}

static void t_ask_unc_only_an_open_lost_deletion_stops_an_edit(ctest_t *test) {
    ask_unc_lose_the_deletion(test, EDITORIAL_PUB_FAILED_STATE);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_EDIT, ASK_UNC_POST, ",\"text\":\"Better\""), 0);
    ask_unc_lose_the_deletion(test, EDITORIAL_PUB_LIVE_STATE);
    posting_ask_bench_follow()->actions[0].status = PUB_FOLLOW_STATUS_IN_FLIGHT;
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_EDIT, ASK_UNC_POST, ",\"text\":\"Better\""), 0);
    ask_unc_lose_the_deletion(test, EDITORIAL_PUB_LIVE_STATE);
    posting_ask_bench_follow()->actions[0].operation = CHANNELS_OP_EDIT;
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_EDIT, ASK_UNC_POST, ",\"text\":\"Better\""), 0);
}

static void ask_unc_refuse_the_deletion(ctest_t *test, uint8_t post_state, uint8_t asked_again) {
    pub_follow_action *action = &posting_ask_bench_follow()->actions[0];
    ask_unc_lose_the_deletion(test, EDITORIAL_PUB_LIVE_STATE);
    posting_ask_bench_posts()->entries[0].state = post_state;
    memcpy(action->old_pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    memcpy(action->post_id, posting_ask_bench_pubs()->records[0].post_id, EDITORIAL_ID_BYTES);
    ask_unc_channel(EDITORIAL_CHAN_CAN_DELETE);
    action->status = PUB_FOLLOW_STATUS_FAILED;
    action->asked_again = asked_again;
    action->revision = 1u;
    action->remote_id_bytes = 2u;
    memcpy(action->remote_id, "42", 2u);
}

static void ask_unc_withdraw_gives(ctest_t *test, uint32_t asked, uint32_t closed, uint32_t withdrawn) {
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_WITHDRAW, ASK_UNC_POST, ""), 0);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_unc_bench, EDITORIAL_PUB_FOLLOW_OP), asked);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_unc_bench, EDITORIAL_PUB_FOLLOW_CLOSED), closed);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_unc_bench, EDITORIAL_WITHDRAW_WANTED), withdrawn);
    CHECK_EQ_U64(test, strstr(ask_unc_words, "The channel is asked once more to delete the message.") != NULL, asked);
}

static void t_ask_unc_withdraw_repeats_a_refused_deletion_once(ctest_t *test) {
    ask_unc_refuse_the_deletion(test, EDITORIAL_POST_WITHDRAWN_STATE, 0u);
    ask_unc_withdraw_gives(test, 1u, 0u, 0u);
    ask_unc_refuse_the_deletion(test, EDITORIAL_POST_WITHDRAWN_STATE, 1u);
    ask_unc_withdraw_is_refused(test);
    ask_unc_refuse_the_deletion(test, EDITORIAL_POST_REJECTED_STATE, 0u);
    ask_unc_withdraw_gives(test, 1u, 0u, 0u);
    ask_unc_refuse_the_deletion(test, EDITORIAL_POST_REJECTED_STATE, 1u);
    ask_unc_withdraw_gives(test, 0u, 0u, 1u);
    CHECK(test, strstr(ask_unc_words, "call resolve with pub_id=") != NULL);
}

static void t_ask_unc_every_withdrawal_of_an_open_post_asks_again(ctest_t *test) {
    static const uint8_t open_states[] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_APPROVED_STATE,
                                          EDITORIAL_POST_SCHEDULED_STATE};
    for (size_t index = 0; index < 4u; index++) {
        ask_unc_refuse_the_deletion(test, open_states[index], 0u);
        ask_unc_withdraw_gives(test, 1u, 0u, 1u);
        ask_unc_refuse_the_deletion(test, open_states[index], 1u);
        ask_unc_withdraw_gives(test, 1u, 0u, 1u);
    }
}

static void t_ask_unc_a_deleted_message_is_never_deleted_again(ctest_t *test) {
    pub_follow_state *follow = posting_ask_bench_follow();
    ask_unc_refuse_the_deletion(test, EDITORIAL_POST_DRAFT, 0u);
    memcpy(follow->marks[0].pub_id, follow->actions[0].pub_id, EDITORIAL_ID_BYTES);
    follow->marks[0].channel = 1u;
    follow->marks[0].used = 1u;
    follow->mark_count = 1u;
    ask_unc_withdraw_gives(test, 0u, 0u, 1u);
    ask_unc_refuse_the_deletion(test, EDITORIAL_POST_DRAFT, 0u);
    posting_ask_bench_pubs()->records[0].state = EDITORIAL_PUB_FAILED_STATE;
    ask_unc_withdraw_gives(test, 0u, 0u, 1u);
}

static void t_ask_unc_a_channel_that_cannot_delete_is_not_asked(ctest_t *test) {
    ask_unc_refuse_the_deletion(test, EDITORIAL_POST_WITHDRAWN_STATE, 0u);
    ask_unc_channel(0);
    ask_unc_withdraw_is_refused(test);
}

static void t_ask_unc_a_queued_deletion_that_cannot_run_is_left_to_a_person(ctest_t *test) {
    static const uint8_t states[] = {EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_POST_REJECTED_STATE};
    for (size_t index = 0; index < sizeof states; index++) {
        editorial_pub_follow_alert alert = {0};
        ask_unc_refuse_the_deletion(test, states[index], 0u);
        posting_ask_bench_follow()->actions[0].status = PUB_FOLLOW_STATUS_PENDING;
        ask_unc_channel(0);
        ask_unc_withdraw_gives(test, 0u, 0u, 0u);
        CHECK(test, strstr(ask_unc_words, "Simple has deleted nothing: it cannot delete posts on this channel any more.") != NULL);
        CHECK_EQ_U64(test, posting_ask_bench_count(&ask_unc_bench, EDITORIAL_PUB_FOLLOW_ALERT), 1);
        CHECK(test, posting_ask_bench_payload(&ask_unc_bench, EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert));
        CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE);
        CHECK_EQ_U64(test, posting_ask_bench_pubs()->records[0].state, EDITORIAL_PUB_LIVE_STATE);
        posting_ask_bench_follow()->actions[0].status = PUB_FOLLOW_STATUS_IN_FLIGHT;
        ask_unc_withdraw_gives(test, 0u, 0u, 0u);
        CHECK_EQ_STR(test, ask_unc_words, "Wait: the message is being deleted. `alerts` says so if that fails.");
    }
}

static void t_ask_unc_a_running_deletion_is_never_closed(ctest_t *test) {
    static const uint8_t running[] = {PUB_FOLLOW_STATUS_PENDING, PUB_FOLLOW_STATUS_IN_FLIGHT};
    static const uint8_t states[] = {EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_POST_REJECTED_STATE};
    for (size_t index = 0; index < 4u; index++) {
        ask_unc_refuse_the_deletion(test, states[index / 2u], 1u);
        posting_ask_bench_follow()->actions[0].status = running[index % 2u];
        ask_unc_withdraw_gives(test, 0u, 0u, 0u);
        CHECK_EQ_STR(test, ask_unc_words, "Wait: the message is being deleted. `alerts` says so if that fails.");
    }
}

static void t_ask_unc_another_place_is_told_and_not_asked(ctest_t *test) {
    static const uint8_t before[] = {PUB_FOLLOW_STATUS_FAILED, PUB_FOLLOW_STATUS_PENDING};
    editorial_pub_follow_alert alert = {0};
    for (size_t index = 0; index < 2u; index++) {
        ask_unc_refuse_the_deletion(test, EDITORIAL_POST_WITHDRAWN_STATE, 0u);
        posting_ask_bench_follow()->actions[0].status = before[index];
        CHECK(test, posting_ask_bench_seed_place(1u, EDITORIAL_ROUTE_ID_CHAT, "-1005556667778"));
        ask_unc_withdraw_gives(test, 0u, 0u, 0u);
        CHECK_EQ_U64(test, posting_ask_bench_count(&ask_unc_bench, EDITORIAL_PUB_FOLLOW_ALERT), 1);
        CHECK(test, posting_ask_bench_payload(&ask_unc_bench, EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert));
        CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_PLACE_MOVED);
        CHECK_EQ_MEM(test, alert.pub_id, EDITORIAL_ID_BYTES, posting_ask_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    }
    posting_ask_bench_follow()->actions[0].status = PUB_FOLLOW_STATUS_IN_FLIGHT;
    ask_unc_withdraw_gives(test, 0u, 0u, 0u);
    CHECK_EQ_STR(test, ask_unc_words, "Wait: the message is being deleted. `alerts` says so if that fails.");
}

static void t_ask_unc_a_lost_deletion_beside_a_refused_one_stays_open(ctest_t *test) {
    posting_ask_bench_pub_spec second = ask_unc_pub(EDITORIAL_PUB_LIVE_STATE);
    pub_follow_state *follow = posting_ask_bench_follow();
    second.num = 2u;
    second.revision = 2u;
    ask_unc_refuse_the_deletion(test, EDITORIAL_POST_WITHDRAWN_STATE, 0u);
    CHECK(test, posting_ask_bench_seed_pub(&second));
    follow->actions[1] = follow->actions[0];
    memcpy(follow->actions[1].pub_id, posting_ask_bench_pubs()->records[1].pub_id, EDITORIAL_ID_BYTES);
    follow->actions[1].status = PUB_FOLLOW_STATUS_UNKNOWN;
    follow->action_count = 2u;
    ask_unc_withdraw_gives(test, 1u, 0u, 0u);
    follow->actions[0].asked_again = 1u;
    ask_unc_withdraw_is_refused(test);
    CHECK(test, strstr(ask_unc_words, "Simple has deleted nothing: the number of this message is not known.") != NULL);
}

static void t_ask_unc_a_refused_deletion_of_a_typed_number_is_not_repeated(ctest_t *test) {
    static const uint8_t held[] = {PUB_FOLLOW_STATUS_FAILED, PUB_FOLLOW_STATUS_PENDING};
    editorial_pub_follow_alert alert = {0};
    for (size_t index = 0; index < 2u; index++) {
        ask_unc_refuse_the_deletion(test, EDITORIAL_POST_WITHDRAWN_STATE, 0u);
        posting_ask_bench_pubs()->records[0].is_number_typed = 1u;
        posting_ask_bench_pubs()->records[0].remote_id_bytes = 2u;
        posting_ask_bench_follow()->actions[0].status = held[index];
        ask_unc_withdraw_gives(test, 0u, 0u, 0u);
        CHECK(test, posting_ask_bench_payload(&ask_unc_bench, EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert));
        CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_PERSON);
        CHECK(test, strstr(ask_unc_words, "Simple has deleted nothing: the number of this message was typed by hand") != NULL);
        posting_ask_bench_follow()->actions[0].status = PUB_FOLLOW_STATUS_FAILED;
        posting_ask_bench_follow()->actions[0].asked_again = 1u;
        ask_unc_withdraw_is_refused(test);
    }
}

CTEST_SUITE("posting_ask_unclear",
            {"a_refused_deletion_of_a_typed_number_is_not_repeated", t_ask_unc_a_refused_deletion_of_a_typed_number_is_not_repeated},
            {"a_channel_that_cannot_delete_is_not_asked", t_ask_unc_a_channel_that_cannot_delete_is_not_asked},
            {"a_queued_deletion_that_cannot_run_is_left_to_a_person", t_ask_unc_a_queued_deletion_that_cannot_run_is_left_to_a_person},
            {"a_running_deletion_is_never_closed", t_ask_unc_a_running_deletion_is_never_closed},
            {"another_place_is_told_and_not_asked", t_ask_unc_another_place_is_told_and_not_asked},
            {"a_lost_deletion_beside_a_refused_one_stays_open", t_ask_unc_a_lost_deletion_beside_a_refused_one_stays_open},
            {"a_lost_deletion_stops_an_edit_until_it_is_closed", t_ask_unc_a_lost_deletion_stops_an_edit_until_it_is_closed},
            {"only_an_open_lost_deletion_stops_an_edit", t_ask_unc_only_an_open_lost_deletion_stops_an_edit},
            {"only_an_unclear_one_can_be_settled", t_ask_unc_only_an_unclear_one_can_be_settled},
            {"one_that_waits_for_a_step_is_not_called_settled", t_ask_unc_one_that_waits_for_a_step_is_not_called_settled},
            {"a_desk_run_is_never_repeated", t_ask_unc_a_desk_run_is_never_repeated},
            {"an_edit_is_never_sent_as_a_post", t_ask_unc_an_edit_is_never_sent_as_a_post},
            {"a_withdrawn_or_newer_post_is_not_sent_again", t_ask_unc_a_withdrawn_or_newer_post_is_not_sent_again},
            {"edit_waits_until_it_is_settled", t_ask_unc_edit_waits_until_it_is_settled},
            {"another_revision_waits_until_it_is_settled", t_ask_unc_another_revision_waits_until_it_is_settled},
            {"withdraw_asks_for_the_look", t_ask_unc_withdraw_asks_for_the_look},
            {"withdraw_repeats_a_refused_deletion_once", t_ask_unc_withdraw_repeats_a_refused_deletion_once},
            {"every_withdrawal_of_an_open_post_asks_again", t_ask_unc_every_withdrawal_of_an_open_post_asks_again},
            {"a_deleted_message_is_never_deleted_again", t_ask_unc_a_deleted_message_is_never_deleted_again})
