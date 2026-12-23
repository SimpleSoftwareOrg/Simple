#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/system/tests/inbox_actor_bench.h"

static const char inbox_page_actor_account[] = "hook_page_actor_acct_01";
static const char inbox_page_actor_comment[] = "cmt_page_actor_001";
static const char inbox_page_actor_body[] =
    "{\"object\":\"page\",\"entry\":[{\"id\":\"hook_page_actor_acct_01\",\"time\":1769939990,"
    "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"cmt_page_actor_001\","
    "\"post_id\":\"post_page_actor_001\",\"from\":{\"id\":\"hook_page_actor_guest\"},"
    "\"message\":\"guest comment\",\"created_time\":1769939990,\"verb\":\"add\"}}]}]}";
static const char inbox_page_actor_text[] = "Hi \"team\" \\ line1\r\n{{FACEBOOK_PAGE_TOKEN}} <PAGE>";
static const char inbox_page_actor_expect_body[] =
    "message=Hi%20%22team%22%20%5C%20line1%0D%0A%7B%7BFACEBOOK_PAGE_TOKEN%7D%7D%20%3CPAGE%3E";
static const char inbox_page_actor_expect_path[] = "/v26.0/cmt_page_actor_001/comments";

static bool inbox_page_actor_set_hook_settings(void) {
    unsigned char room[sizeof(sources_hook_settings) + sizeof(sources_hook_account)];
    sources_hook_settings settings = {.dm_window_s = 86400, .comment_window_s = 3600, .account_count = 1};
    sources_hook_account account = {.product = SOURCES_HOOK_PRODUCT_PAGE};
    if (!hooks_in_account_hash(core_str_from_cstr(inbox_page_actor_account), account.account_hash)) {
        return false;
    }
    memcpy(room, &settings, sizeof settings);
    memcpy(room + sizeof settings, &account, sizeof account);
    return actor_bench_push(SOURCES_HOOK_SETTINGS, room, sizeof room);
}

static bool inbox_page_actor_deliver_comment(void) {
    uint8_t body_hash[32];
    uint32_t body_len = 0U;
    hooks_received received;
    if (!actor_bench_put_blob(inbox_page_actor_body, body_hash, &body_len)) return false;
    memset(&received, 0, sizeof received);
    memcpy(received.blob_hash, body_hash, 32U);
    received.arrived_utc = ACTOR_BASE_UTC;
    received.byte_count = body_len;
    received.product = SOURCES_HOOK_PRODUCT_PAGE;
    return actor_bench_push(SOURCES_HOOKS_RECEIVED, &received, sizeof received);
}

static bool inbox_page_actor_open_comment(uint8_t out_thread[16]) {
    uint8_t comment_hash[32];
    uint32_t comment_len = 0U;
    if (!actor_bench_open_fresh()) return false;
    if (!inbox_page_actor_set_hook_settings()) return false;
    if (!inbox_page_actor_deliver_comment()) return false;
    if (!actor_bench_put_blob(inbox_page_actor_comment, comment_hash, &comment_len)) return false;
    if (actor_bench_messages_state()->message_count != 1U) return false;
    memcpy(out_thread, actor_bench_messages_state()->messages[0].thread_id, 16U);
    return true;
}

typedef struct inbox_page_actor_draft_result {
    uint8_t reply_id[16];
    uint8_t text_hash[32];
} inbox_page_actor_draft_result;

static bool inbox_page_actor_draft(const uint8_t thread_id[16], uint8_t nonce, const char *text,
                                   inbox_page_actor_draft_result *out_result) {
    actor_draft_spec spec = {.thread_id = thread_id, .nonce_tag = nonce, .author_kind = 1, .text = text};
    return actor_bench_draft(&spec, out_result->reply_id, out_result->text_hash);
}

static bool inbox_page_actor_reply(const uint8_t thread_id[16], uint8_t nonce, const char *text,
                                   uint8_t out_reply[16]) {
    inbox_page_actor_draft_result result;
    if (!inbox_page_actor_draft(thread_id, nonce, text, &result)) return false;
    memcpy(out_reply, result.reply_id, 16U);
    return actor_bench_approve(out_reply, result.text_hash);
}

static void inbox_page_actor_script(actor_twin_state *twin, https_outcome outcome, uint16_t status,
                                    const char *body) {
    twin->reply_scripts[0] = (actor_twin_script){
        .outcome = outcome, .status = status, .exchanged = 1U, .body = body};
    twin->reply_script_count = 1U;
}

static void inbox_page_actor_check_sent_wire(ctest_t *test) {
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_method, "POST");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_host, "graph.facebook.com");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_path, inbox_page_actor_expect_path);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_type, "application/x-www-form-urlencoded");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_body, inbox_page_actor_expect_body);
}

static void inbox_page_actor_check_sent_auth_state(ctest_t *test, const uint8_t reply_id[16]) {
    CHECK(test, strncmp(actor_bench_twin()->last_reply_auth, "Bearer ", 7U) == 0);
    CHECK(test, strlen(actor_bench_twin()->last_reply_auth) > 7U);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 4);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 3);
}

static void inbox_page_actor_check_hidden(ctest_t *test) {
    CHECK(test, actor_bench_log_lacks(inbox_page_actor_comment));
    CHECK(test, actor_bench_log_lacks("line1"));
    CHECK(test, actor_bench_log_lacks("{{FACEBOOK_PAGE_TOKEN}}"));
    CHECK(test, actor_bench_log_lacks("PAGE>"));
    CHECK(test, actor_bench_log_lacks(inbox_page_actor_account));
    CHECK(test, actor_bench_log_lacks("FAKE_ACTOR_PAGE_TOKEN_001"));
}

static void t_inbox_page_comment_reply_sent_once_escaped_and_hidden(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_page_actor_open_comment(thread_id));
    CHECK(test, inbox_page_actor_reply(thread_id, 0x11U, inbox_page_actor_text, reply_id));
    CHECK(test, actor_bench_tick(1U));
    inbox_page_actor_check_sent_wire(test);
    inbox_page_actor_check_sent_auth_state(test, reply_id);
    CHECK(test, actor_bench_tick(30U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    inbox_page_actor_check_hidden(test);
}

static void t_inbox_page_comment_refusal_fails_once_message_open(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_page_actor_open_comment(thread_id));
    inbox_page_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 400,
                            "{\"error\":{\"code\":100,\"message\":\"page-far-secret-err\"}}");
    CHECK(test, inbox_page_actor_reply(thread_id, 0x12U, "Will be refused", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, actor_bench_log_lacks("page-far-secret-err"));
}

static void t_inbox_page_comment_unauthorized_fails_bad_config_without_retry(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_page_actor_open_comment(thread_id));
    inbox_page_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 401,
                            "{\"error\":{\"code\":190,\"message\":\"page-token-expired\"}}");
    CHECK(test, inbox_page_actor_reply(thread_id, 0x13U, "Needs new token", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, actor_bench_log_lacks("page-token-expired"));
}

static void t_inbox_page_comment_timeout_ends_unknown_and_never_resends(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_page_actor_open_comment(thread_id));
    inbox_page_actor_script(actor_bench_twin(), HTTPS_TIMEOUT, 0, NULL);
    CHECK(test, inbox_page_actor_reply(thread_id, 0x14U, "Page timed out", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
}

static void t_inbox_page_comment_restart_in_flight_ends_unknown_without_resend(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_page_actor_open_comment(thread_id));
    actor_bench_twin()->pause_send = true;
    CHECK(test, inbox_page_actor_reply(thread_id, 0x15U, "Page crash mid flight", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK(test, actor_bench_restart_host());
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
}

static void t_inbox_page_comment_withdrawn_not_sent(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    mail_reply_withdraw withdraw = {.person = 1};
    CHECK(test, inbox_page_actor_open_comment(thread_id));
    actor_bench_twin()->pause_send_wanted = true;
    actor_bench_twin()->pause_send = true;
    CHECK(test, inbox_page_actor_reply(thread_id, 0x16U, "Withdraw page reply", reply_id));
    memcpy(withdraw.reply_id, reply_id, 16U);
    CHECK(test, actor_bench_push(MAIL_REPLY_WITHDRAW, &withdraw, sizeof withdraw));
    actor_bench_twin()->pause_send_wanted = false;
    actor_bench_twin()->pause_send = false;
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 7);
}

static void t_inbox_page_comment_erased_thread_not_sent(ctest_t *test) {
    uint8_t thread_id[16];
    inbox_page_actor_draft_result result;
    mail_thread_erased erased = {.person = 1};
    CHECK(test, inbox_page_actor_open_comment(thread_id));
    CHECK(test, inbox_page_actor_draft(thread_id, 0x17U, "Erase page reply", &result));
    memcpy(erased.thread_id, thread_id, 16U);
    CHECK(test, actor_bench_push(MAIL_THREAD_ERASED, &erased, sizeof erased));
    CHECK(test, actor_bench_approve(result.reply_id, result.text_hash));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK(test, mail_replies_find(actor_bench_replies_state(), result.reply_id)->state != 4);
}

static void t_inbox_page_comment_outside_window_not_sent(ctest_t *test) {
    uint8_t thread_id[16];
    inbox_page_actor_draft_result result;
    CHECK(test, inbox_page_actor_open_comment(thread_id));
    CHECK(test, inbox_page_actor_draft(thread_id, 0x18U, "Outside page window", &result));
    CHECK(test, actor_bench_tick(3600U));
    CHECK(test, actor_bench_approve(result.reply_id, result.text_hash));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), result.reply_id)->state, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
}

static void t_inbox_page_messenger_and_review_threads_still_go_to_senders(ctest_t *test) {
    actor_seed_spec telegram_spec = {.channel = 1, .tag = 0x19U, .store_blob = true,
                                     .chat_text = "55123456789"};
    actor_seed_spec review_spec = {.channel = 2, .tag = 0x1aU, .store_blob = true,
                                   .chat_text = "rv-page-actor-01"};
    uint8_t telegram_thread[16];
    uint8_t review_thread[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh() && actor_bench_set_numbers());
    CHECK(test, actor_bench_seed_thread(&telegram_spec, telegram_thread));
    CHECK(test, actor_bench_seed_thread(&review_spec, review_thread));
    CHECK(test, inbox_page_actor_reply(telegram_thread, 0x1bU, "Still messenger", reply_id));
    CHECK(test, inbox_page_actor_reply(review_thread, 0x1cU, "Still reviews", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_host, "mybusiness.googleapis.com");
    CHECK(test, strstr(actor_bench_twin()->last_body, "\"chat_id\":\"55123456789\"") != NULL);
}

CTEST_SUITE("inbox_hooks_actor",
            {"page_comment_reply_sent_once_escaped_and_hidden",
             t_inbox_page_comment_reply_sent_once_escaped_and_hidden},
            {"page_comment_refusal_fails_once_message_open",
             t_inbox_page_comment_refusal_fails_once_message_open},
            {"page_comment_unauthorized_fails_bad_config_without_retry",
             t_inbox_page_comment_unauthorized_fails_bad_config_without_retry},
            {"page_comment_timeout_ends_unknown_and_never_resends",
             t_inbox_page_comment_timeout_ends_unknown_and_never_resends},
            {"page_comment_restart_in_flight_ends_unknown_without_resend",
             t_inbox_page_comment_restart_in_flight_ends_unknown_without_resend},
            {"page_comment_withdrawn_not_sent", t_inbox_page_comment_withdrawn_not_sent},
            {"page_comment_erased_thread_not_sent", t_inbox_page_comment_erased_thread_not_sent},
            {"page_comment_outside_window_not_sent", t_inbox_page_comment_outside_window_not_sent},
            {"page_messenger_and_review_threads_still_go_to_senders",
             t_inbox_page_messenger_and_review_threads_still_go_to_senders})
