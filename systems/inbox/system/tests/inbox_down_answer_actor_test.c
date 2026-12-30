#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/tests/inbox_actor_bench.h"

enum {
    CHANNEL_BOT = 1,
    CHANNEL_REVIEWS = 2,
    REPLY_FAILED = 5,
    REPLY_UNKNOWN = 6,
    UNKNOWN_BAD_ANSWER = 4,
    MESSAGE_OPEN = 1,
    WAIT_NAMED_S = 5
};

typedef struct down_answer {
    const char *body;
    uint16_t status;
    uint8_t reserved[6];
} down_answer;

typedef struct down_reply {
    uint8_t reply_id[16];
    uint8_t text_hash[32];
} down_reply;

static bool down_reply_sent(uint8_t channel, const actor_twin_script *script, down_reply *reply) {
    actor_seed_spec seed = {.channel = channel, .tag = 0x51U, .store_blob = true,
                            .chat_text = channel == CHANNEL_BOT ? "55123456789" : "rv-0001"};
    uint8_t thread_id[16];
    actor_draft_spec draft = {.thread_id = thread_id, .nonce_tag = 0x61U, .author_kind = 1, .text = "See you tonight"};
    if (!actor_bench_open_fresh() || !actor_bench_set_numbers()) return false;
    actor_bench_twin()->send_scripts[0] = *script;
    actor_bench_twin()->send_script_count = 1U;
    actor_bench_twin()->reply_scripts[0] = *script;
    actor_bench_twin()->reply_script_count = 1U;
    if (!actor_bench_seed_thread(&seed, thread_id)) return false;
    if (!actor_bench_draft(&draft, reply->reply_id, reply->text_hash)) return false;
    return actor_bench_approve(reply->reply_id, reply->text_hash) && actor_bench_tick(1U);
}

static uint32_t down_calls(uint8_t channel) {
    return channel == CHANNEL_BOT ? actor_bench_twin()->send_calls : actor_bench_twin()->reply_calls;
}

static bool down_wait(uint32_t seconds) {
    for (uint32_t second = 0U; second < seconds; second++) {
        if (!actor_bench_tick(1U)) return false;
    }
    return true;
}

static void check_unknown_and_sent_once(ctest_t *test, uint8_t channel, const down_answer *answer) {
    actor_twin_script script = {.outcome = HTTPS_ANSWERED, .status = answer->status, .exchanged = 1,
                                .retry_after_s = WAIT_NAMED_S, .body = answer->body};
    const mail_reply_slot *slot;
    down_reply reply;
    CHECK(test, down_reply_sent(channel, &script, &reply));
    CHECK_EQ_U64(test, down_calls(channel), 1);
    CHECK(test, down_wait(WAIT_NAMED_S + 5U));
    CHECK_EQ_U64(test, down_calls(channel), 1);
    slot = mail_replies_find(actor_bench_replies_state(), reply.reply_id);
    CHECK_EQ_U64(test, slot->state, REPLY_UNKNOWN);
    CHECK_EQ_U64(test, slot->unknown_reason, UNKNOWN_BAD_ANSWER);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, MESSAGE_OPEN);
    CHECK(test, actor_bench_approve(reply.reply_id, reply.text_hash));
    CHECK(test, down_wait(3U));
    CHECK_EQ_U64(test, down_calls(channel), 1);
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 0);
}

static void t_a_bot_that_is_down_and_names_a_code_gets_the_reply_once(ctest_t *test) {
    static const down_answer answers[] = {
        {.status = 500, .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":5}}"},
        {.status = 502, .body = "{\"ok\":false,\"error_code\":401}"},
        {.status = 503, .body = "{\"ok\":false,\"error_code\":403}"},
        {.status = 500, .body = "{\"ok\":false,\"error_code\":400}"},
        {.status = 599, .body = "{\"ok\":false,\"error_code\":413}"},
        {.status = 500, .body = "{\"ok\":false,\"error_code\":500}"}};
    for (size_t index = 0U; index < sizeof answers / sizeof answers[0]; index++) {
        check_unknown_and_sent_once(test, CHANNEL_BOT, &answers[index]);
    }
}

static void t_a_review_side_that_is_down_and_names_a_code_gets_the_reply_once(ctest_t *test) {
    static const down_answer answers[] = {{.status = 500, .body = "{\"error\":{\"code\":429}}"},
                                          {.status = 502, .body = "{\"error\":{\"code\":401}}"},
                                          {.status = 503, .body = "{\"error\":{\"code\":403}}"},
                                          {.status = 500, .body = "{\"error\":{\"code\":400}}"},
                                          {.status = 599, .body = "{\"error\":{\"code\":413}}"},
                                          {.status = 500, .body = "{\"error\":{\"code\":500}}"}};
    for (size_t index = 0U; index < sizeof answers / sizeof answers[0]; index++) {
        check_unknown_and_sent_once(test, CHANNEL_REVIEWS, &answers[index]);
    }
}

static void check_refused_and_may_go_again(ctest_t *test, uint8_t channel, const char *body) {
    actor_twin_script script = {.outcome = HTTPS_ANSWERED, .status = 400, .exchanged = 1, .body = body};
    down_reply reply;
    CHECK(test, down_reply_sent(channel, &script, &reply));
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply.reply_id)->state, REPLY_FAILED);
    CHECK(test, actor_bench_approve(reply.reply_id, reply.text_hash));
    CHECK(test, down_wait(3U));
    CHECK_EQ_U64(test, down_calls(channel), 2);
}

static void t_a_reply_that_was_refused_goes_again_when_approved_again(ctest_t *test) {
    check_refused_and_may_go_again(test, CHANNEL_BOT, "{\"ok\":false,\"error_code\":400}");
    check_refused_and_may_go_again(test, CHANNEL_REVIEWS, "{\"error\":{\"code\":400}}");
}

CTEST_SUITE("inbox_down_answer_actor",
           {"a_bot_that_is_down_and_names_a_code_gets_the_reply_once",
            t_a_bot_that_is_down_and_names_a_code_gets_the_reply_once},
           {"a_review_side_that_is_down_and_names_a_code_gets_the_reply_once",
            t_a_review_side_that_is_down_and_names_a_code_gets_the_reply_once},
           {"a_reply_that_was_refused_goes_again_when_approved_again",
            t_a_reply_that_was_refused_goes_again_when_approved_again})
