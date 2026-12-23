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
            CHECK(test, strstr(ask_unc_words, state == EDITORIAL_PUB_UNKNOWN_STATE ? "still looking" : "it is known how") != NULL);
        }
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
        CHECK(test, strstr(ask_unc_words, "call resolve with pub_id=30000000000000000000000000000001") != NULL);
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

static void t_ask_unc_a_lost_deletion_stops_an_edit_until_withdraw(ctest_t *test) {
    pub_follow_state *follow = posting_ask_bench_follow();
    ask_unc_lose_the_deletion(test, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_EDIT, ASK_UNC_POST, ",\"text\":\"Better\""), POSTING_REASON_UNCLEAR);
    CHECK(test, strstr(ask_unc_words, "call withdraw. After that, edit it.") != NULL);
    CHECK_EQ_U64(test, ask_unc_sends(), 0);
    CHECK_EQ_U64(test, ask_unc_call(test, POSTING_TOOL_WITHDRAW, ASK_UNC_POST, ""), 0);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_unc_bench, EDITORIAL_PUB_FOLLOW_CLOSED), 1);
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

CTEST_SUITE("posting_ask_unclear",
            {"a_lost_deletion_stops_an_edit_until_withdraw", t_ask_unc_a_lost_deletion_stops_an_edit_until_withdraw},
            {"only_an_open_lost_deletion_stops_an_edit", t_ask_unc_only_an_open_lost_deletion_stops_an_edit},
            {"only_an_unclear_one_can_be_settled", t_ask_unc_only_an_unclear_one_can_be_settled},
            {"a_desk_run_is_never_repeated", t_ask_unc_a_desk_run_is_never_repeated},
            {"an_edit_is_never_sent_as_a_post", t_ask_unc_an_edit_is_never_sent_as_a_post},
            {"a_withdrawn_or_newer_post_is_not_sent_again", t_ask_unc_a_withdrawn_or_newer_post_is_not_sent_again},
            {"edit_waits_until_it_is_settled", t_ask_unc_edit_waits_until_it_is_settled},
            {"another_revision_waits_until_it_is_settled", t_ask_unc_another_revision_waits_until_it_is_settled},
            {"withdraw_asks_for_the_look", t_ask_unc_withdraw_asks_for_the_look})
