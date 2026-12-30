#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/system/tests/inbox_actor_bench.h"

enum {
    REPLY_FAILED = 5,
    REPLY_UNKNOWN = 6,
    UNKNOWN_BAD_ANSWER = 4,
    MESSAGE_OPEN = 1,
    WINDOW_S = 3600,
    WAIT_NAMED_S = 5
};

typedef struct guest_post {
    const char *body;
    const char *recipient;
} guest_post;

typedef struct far_answer {
    const char *body;
    uint16_t status;
    uint8_t reserved[6];
} far_answer;

typedef struct sent_reply {
    uint8_t reply_id[16];
    uint8_t text_hash[32];
} sent_reply;

static const char page_account[] = "hook_down_acct_01";

static const guest_post page_comment = {
    .recipient = "cmt_down_001",
    .body = "{\"object\":\"page\",\"entry\":[{\"id\":\"hook_down_acct_01\",\"time\":1769939990,"
            "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"cmt_down_001\","
            "\"post_id\":\"post_down_001\",\"from\":{\"id\":\"hook_down_guest\"},"
            "\"message\":\"guest comment\",\"created_time\":1769939990,\"verb\":\"add\"}}]}]}"};

static const guest_post direct_message = {
    .recipient = "hook_down_guest",
    .body = "{\"object\":\"page\",\"entry\":[{\"id\":\"hook_down_acct_01\",\"time\":1769939990,"
            "\"messaging\":[{\"sender\":{\"id\":\"hook_down_guest\"},"
            "\"recipient\":{\"id\":\"hook_down_acct_01\"},\"timestamp\":1769940000000,"
            "\"message\":{\"mid\":\"mid_down_001\",\"text\":\"guest dm text\"}}]}]}"};

static const guest_post *const guest_posts[] = {&page_comment, &direct_message};

static bool push_hook_settings(void) {
    unsigned char room[sizeof(sources_hook_settings) + sizeof(sources_hook_account)];
    sources_hook_settings settings = {.dm_window_s = WINDOW_S, .comment_window_s = WINDOW_S, .account_count = 1};
    sources_hook_account account = {.product = SOURCES_HOOK_PRODUCT_PAGE};
    if (!hooks_in_account_hash(core_str_from_cstr(page_account), account.account_hash)) return false;
    memcpy(room, &settings, sizeof settings);
    memcpy(room + sizeof settings, &account, sizeof account);
    return actor_bench_push(SOURCES_HOOK_SETTINGS, room, sizeof room);
}

static bool open_with_post(const guest_post *post, uint8_t thread_id[16]) {
    uint8_t recipient_hash[32];
    uint32_t recipient_len = 0U;
    hooks_received received = {.arrived_utc = ACTOR_BASE_UTC, .product = SOURCES_HOOK_PRODUCT_PAGE};
    if (!actor_bench_open_fresh() || !push_hook_settings()) return false;
    if (!actor_bench_put_blob(post->body, received.blob_hash, &received.byte_count)) return false;
    if (!actor_bench_push(SOURCES_HOOKS_RECEIVED, &received, sizeof received)) return false;
    if (actor_bench_messages_state()->message_count != 1U) return false;
    memcpy(thread_id, actor_bench_messages_state()->messages[0].thread_id, 16U);
    return actor_bench_put_blob(post->recipient, recipient_hash, &recipient_len);
}

static bool reply_answered_with(const guest_post *post, const far_answer *answer, sent_reply *reply) {
    uint8_t thread_id[16];
    actor_draft_spec draft = {.thread_id = thread_id, .nonce_tag = 0x71U, .author_kind = 1, .text = "See you tonight"};
    if (!open_with_post(post, thread_id)) return false;
    actor_bench_twin()->reply_scripts[0] = (actor_twin_script){
        .outcome = HTTPS_ANSWERED, .status = answer->status, .exchanged = 1U,
        .retry_after_s = WAIT_NAMED_S, .body = answer->body};
    actor_bench_twin()->reply_script_count = 1U;
    if (!actor_bench_draft(&draft, reply->reply_id, reply->text_hash)) return false;
    return actor_bench_approve(reply->reply_id, reply->text_hash) && actor_bench_tick(1U);
}

static bool wait_seconds(uint32_t seconds) {
    for (uint32_t second = 0U; second < seconds; second++) {
        if (!actor_bench_tick(1U)) return false;
    }
    return true;
}

static void check_not_sent_again_by_itself(ctest_t *test, const guest_post *post, const far_answer *answer) {
    const mail_reply_slot *slot;
    sent_reply reply;
    CHECK(test, reply_answered_with(post, answer, &reply));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, wait_seconds(WAIT_NAMED_S + 5U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    slot = mail_replies_find(actor_bench_replies_state(), reply.reply_id);
    CHECK_EQ_U64(test, slot->state, REPLY_UNKNOWN);
    CHECK_EQ_U64(test, slot->unknown_reason, UNKNOWN_BAD_ANSWER);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, MESSAGE_OPEN);
}

static void check_not_sent_again_by_approval(ctest_t *test, const guest_post *post, const far_answer *answer) {
    sent_reply reply;
    CHECK(test, reply_answered_with(post, answer, &reply));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply.reply_id)->state, REPLY_UNKNOWN);
    CHECK(test, actor_bench_approve(reply.reply_id, reply.text_hash));
    CHECK(test, wait_seconds(3U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
}

static void t_a_limit_code_of_a_side_that_is_down_sends_no_second_reply(ctest_t *test) {
    static const far_answer answers[] = {{.status = 500, .body = "{\"error\":{\"code\":4}}"},
                                         {.status = 502, .body = "{\"error\":{\"code\":17}}"},
                                         {.status = 503, .body = "{\"error\":{\"code\":32}}"},
                                         {.status = 500, .body = "{\"error\":{\"code\":613}}"},
                                         {.status = 599, .body = "{\"error\":{\"code\":429}}"}};
    for (size_t post = 0U; post < sizeof guest_posts / sizeof guest_posts[0]; post++) {
        for (size_t index = 0U; index < sizeof answers / sizeof answers[0]; index++) {
            check_not_sent_again_by_itself(test, guest_posts[post], &answers[index]);
        }
    }
}

static void t_a_key_or_refusal_code_of_a_side_that_is_down_locks_the_reply(ctest_t *test) {
    static const far_answer answers[] = {{.status = 500, .body = "{\"error\":{\"code\":190}}"},
                                         {.status = 502, .body = "{\"error\":{\"code\":10}}"},
                                         {.status = 503, .body = "{\"error\":{\"code\":200}}"},
                                         {.status = 500, .body = "{\"error\":{\"code\":100}}"},
                                         {.status = 599, .body = "{\"error\":{\"code\":368}}"}};
    for (size_t post = 0U; post < sizeof guest_posts / sizeof guest_posts[0]; post++) {
        for (size_t index = 0U; index < sizeof answers / sizeof answers[0]; index++) {
            check_not_sent_again_by_approval(test, guest_posts[post], &answers[index]);
        }
    }
}

static void t_a_true_limit_goes_again_and_a_true_refusal_after_approval(ctest_t *test) {
    static const far_answer limited = {.status = 400, .body = "{\"error\":{\"code\":613}}"};
    static const far_answer refused = {.status = 400, .body = "{\"error\":{\"code\":100}}"};
    sent_reply reply;
    CHECK(test, reply_answered_with(&direct_message, &limited, &reply));
    CHECK(test, wait_seconds(WAIT_NAMED_S + 5U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 2);
    CHECK(test, reply_answered_with(&direct_message, &refused, &reply));
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply.reply_id)->state, REPLY_FAILED);
    CHECK(test, actor_bench_approve(reply.reply_id, reply.text_hash));
    CHECK(test, wait_seconds(3U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 2);
}

CTEST_SUITE("inbox_hooks_down_actor",
            {"a_limit_code_of_a_side_that_is_down_sends_no_second_reply",
             t_a_limit_code_of_a_side_that_is_down_sends_no_second_reply},
            {"a_key_or_refusal_code_of_a_side_that_is_down_locks_the_reply",
             t_a_key_or_refusal_code_of_a_side_that_is_down_locks_the_reply},
            {"a_true_limit_goes_again_and_a_true_refusal_after_approval",
             t_a_true_limit_goes_again_and_a_true_refusal_after_approval})
