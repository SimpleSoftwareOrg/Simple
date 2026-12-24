#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

static const char ASK_HELD_OFF[] = "The message is still on the channel, and Simple does not delete it now: the channel is switched off. Delete it"
                                   " there by hand, then call resolve with pub_id=30000000000000000000000000000001 and outcome \"not_online\".";
static const char ASK_HELD_PAUSED[] = "The message is still on the channel, and Simple does not delete it now: the channel asked for a pause. It"
                                      " deletes it by itself after the pause.";

static posting_ask_bench ask_held_bench;
static char ask_held_words[4097];

static void ask_held_channel(void) {
    posting_content_channel *slot = &posting_ask_bench_content()->channels[0];
    slot->has_desc = 1u;
    slot->desc.channel = 1u;
    slot->desc.service = CHANNELS_SERVICE_BOT;
    slot->desc.mode = EDITORIAL_MODE_API;
    slot->desc.flags = EDITORIAL_CHAN_CAN_DELETE;
}

static void ask_held_open(ctest_t *test, uint8_t post_state) {
    const posting_ask_bench_post_spec post = {.num = 1u, .channel = 1u, .text = "Blue Party", .start_utc = POSTING_ASK_BENCH_START_UTC + 216000};
    const posting_ask_bench_pub_spec pub = {.due_utc = POSTING_ASK_BENCH_START_UTC - 600, .num = 1u, .post = 1u, .revision = 1u, .channel = 1u,
                                            .state = EDITORIAL_PUB_LIVE_STATE, .mode = EDITORIAL_MODE_API, .remote_id = "77"};
    CHECK(test, posting_ask_bench_open(&ask_held_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_held_bench, 5, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ask_held_bench, 5, 1), EVTEST_OK);
    CHECK(test, posting_ask_bench_seed_post(&post, NULL));
    CHECK(test, posting_ask_bench_mark_approved(0u));
    CHECK(test, posting_ask_bench_seed_pub(&pub));
    ask_held_channel();
    posting_ask_bench_posts()->entries[0].state = post_state;
}

static void ask_held_deletion(uint8_t status) {
    pub_follow_state *follow = posting_ask_bench_follow();
    follow->action_count = 1u;
    follow->actions[0] = (pub_follow_action){.channel = 1u, .operation = EDITORIAL_FOLLOW_OP_DELETE, .status = status};
    memcpy(follow->actions[0].pub_id, posting_ask_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
}

static uint8_t ask_held_call(ctest_t *test, uint16_t tool, const char *args) {
    const posting_ask_bench_call call = {.tool = tool, .caller = CALL_CALLER_PERSON, .person = 5u, .args = args};
    editorial_posting_answered answer = {0};
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_held_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_held_bench, &answer));
    CHECK(test, posting_ask_bench_words(&ask_held_bench, ask_held_words, sizeof ask_held_words));
    return answer.outcome == POSTING_OUTCOME_OK ? 0u : answer.reason;
}

static uint8_t ask_held_withdraw(ctest_t *test) {
    return ask_held_call(test, POSTING_TOOL_WITHDRAW, "{\"post_id\":\"10000000000000000000000000000001\"}");
}

static uint8_t ask_held_resolve(ctest_t *test, const char *outcome) {
    char args[128];
    (void)snprintf(args, sizeof args, "{\"pub_id\":\"30000000000000000000000000000001\"%s}", outcome);
    return ask_held_call(test, POSTING_TOOL_RESOLVE, args);
}

static void ask_held_says(ctest_t *test, const char *words) {
    CHECK(test, strstr(ask_held_words, words) != NULL);
}

static void t_ask_held_the_first_withdrawal_tells_it(ctest_t *test) {
    ask_held_open(test, EDITORIAL_POST_APPROVED_STATE);
    posting_alerts_note_switch(posting_ask_bench_alerts(), 1u, false);
    CHECK_EQ_U64(test, ask_held_withdraw(test), 0u);
    ask_held_says(test, ASK_HELD_OFF);
    ask_held_open(test, EDITORIAL_POST_APPROVED_STATE);
    posting_stops_pause(&posting_ask_bench_alerts()->stops, 1u, (int64_t)POSTING_ASK_BENCH_START_UTC * 1000000, 900u);
    CHECK_EQ_U64(test, ask_held_withdraw(test), 0u);
    ask_held_says(test, ASK_HELD_PAUSED);
}

static void t_ask_held_a_running_channel_says_nothing_of_it(ctest_t *test) {
    ask_held_open(test, EDITORIAL_POST_APPROVED_STATE);
    CHECK_EQ_U64(test, ask_held_withdraw(test), 0u);
    CHECK(test, strstr(ask_held_words, "does not delete it now") == NULL);
}

static void t_ask_held_the_next_withdrawal_tells_it_again(ctest_t *test) {
    ask_held_open(test, EDITORIAL_POST_WITHDRAWN_STATE);
    ask_held_deletion(PUB_FOLLOW_STATUS_PENDING);
    posting_alerts_note_switch(posting_ask_bench_alerts(), 1u, false);
    CHECK_EQ_U64(test, ask_held_withdraw(test), 0u);
    ask_held_says(test, ASK_HELD_OFF);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_held_bench, EDITORIAL_PUB_FOLLOW_CLOSED), 0u);
}

static void t_ask_held_only_not_online_closes_it(ctest_t *test) {
    ask_held_open(test, EDITORIAL_POST_WITHDRAWN_STATE);
    ask_held_deletion(PUB_FOLLOW_STATUS_PENDING);
    posting_alerts_note_switch(posting_ask_bench_alerts(), 1u, false);
    CHECK_EQ_U64(test, ask_held_resolve(test, ""), 0u);
    ask_held_says(test, ASK_HELD_OFF);
    CHECK_EQ_U64(test, ask_held_resolve(test, ",\"outcome\":\"online\""), POSTING_REASON_BAD_TRANSITION);
    ask_held_says(test, "Nothing changed. The message is still on the channel");
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_held_bench, EDITORIAL_PUB_FOLLOW_CLOSED), 0u);
    CHECK_EQ_U64(test, ask_held_resolve(test, ",\"outcome\":\"not_online\""), 0u);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_held_bench, EDITORIAL_PUB_FOLLOW_CLOSED), 1u);
}

static void t_ask_held_a_deletion_on_its_way_is_not_closed(ctest_t *test) {
    ask_held_open(test, EDITORIAL_POST_WITHDRAWN_STATE);
    ask_held_deletion(PUB_FOLLOW_STATUS_IN_FLIGHT);
    posting_alerts_note_switch(posting_ask_bench_alerts(), 1u, false);
    CHECK_EQ_U64(test, ask_held_resolve(test, ",\"outcome\":\"not_online\""), POSTING_REASON_BAD_TRANSITION);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_held_bench, EDITORIAL_PUB_FOLLOW_CLOSED), 0u);
}

CTEST_SUITE("posting_ask_held", {"the_first_withdrawal_tells_it", t_ask_held_the_first_withdrawal_tells_it},
            {"a_running_channel_says_nothing_of_it", t_ask_held_a_running_channel_says_nothing_of_it},
            {"the_next_withdrawal_tells_it_again", t_ask_held_the_next_withdrawal_tells_it_again},
            {"only_not_online_closes_it", t_ask_held_only_not_online_closes_it},
            {"a_deletion_on_its_way_is_not_closed", t_ask_held_a_deletion_on_its_way_is_not_closed})
