#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/system/tests/inbox_actor_bench.h"

static const char inbox_ig_actor_account[] = "hook_ig_actor_acct_01";
static const char inbox_ig_actor_guest_id[] = "ig_guest_actor_01";
static const char inbox_ig_actor_comment_id[] = "ig_cmt_actor_01";
static const char inbox_ig_actor_comment_body[] =
    "{\"object\":\"instagram\",\"entry\":[{\"id\":\"hook_ig_actor_acct_01\",\"time\":1769939990,"
    "\"changes\":[{\"field\":\"comments\",\"value\":{\"id\":\"ig_cmt_actor_01\","
    "\"media\":{\"id\":\"media_ig_actor_001\"},\"from\":{\"id\":\"ig_guest_actor_01\"},"
    "\"text\":\"guest ig comment\"}}]}]}";
static const char inbox_ig_actor_dm_body[] =
    "{\"object\":\"instagram\",\"entry\":[{\"id\":\"hook_ig_actor_acct_01\",\"time\":1769939990,"
    "\"messaging\":[{\"sender\":{\"id\":\"ig_guest_actor_01\"},"
    "\"recipient\":{\"id\":\"hook_ig_actor_acct_01\"},\"timestamp\":1769940000000,"
    "\"message\":{\"mid\":\"mid_ig_actor_001\",\"text\":\"guest ig dm\"}}]}]}";
static const char inbox_ig_actor_text[] = "Hi \"team\" \\ line1\r\n{{IG_ACCESS_TOKEN}} <IG>";
static const char inbox_ig_actor_comment_expect_body[] =
    "message=Hi%20%22team%22%20%5C%20line1%0D%0A%7B%7BIG_ACCESS_TOKEN%7D%7D%20%3CIG%3E";
static const char inbox_ig_actor_dm_expect_body[] =
    "recipient=%7B%22id%22%3A%22ig_guest_actor_01%22%7D&messaging_type=RESPONSE&message="
    "Hi%20%22team%22%20%5C%20line1%0D%0A%7B%7BIG_ACCESS_TOKEN%7D%7D%20%3CIG%3E";
static const char inbox_ig_actor_comment_answer[] = "{\"id\":\"ig_comment_reply_7001\"}";
static const char inbox_ig_actor_dm_answer[] =
    "{\"recipient_id\":\"ig_guest_actor_01\",\"message_id\":\"m_ig_reply_7001\"}";

static bool inbox_ig_actor_set_hook_settings(void) {
    unsigned char room[sizeof(sources_hook_settings) + sizeof(sources_hook_account)];
    sources_hook_settings settings = {.dm_window_s = 3600, .comment_window_s = 3600, .account_count = 1};
    sources_hook_account account = {.product = SOURCES_HOOK_PRODUCT_INSTAGRAM};
    if (!hooks_in_account_hash(core_str_from_cstr(inbox_ig_actor_account), account.account_hash)) return false;
    memcpy(room, &settings, sizeof settings);
    memcpy(room + sizeof settings, &account, sizeof account);
    return actor_bench_push(SOURCES_HOOK_SETTINGS, room, sizeof room);
}

static bool inbox_ig_actor_deliver(const char *body) {
    uint8_t body_hash[32];
    uint32_t body_len = 0U;
    sources_hook_received received;
    if (!actor_bench_put_blob(body, body_hash, &body_len)) return false;
    memset(&received, 0, sizeof received);
    memcpy(received.blob_hash, body_hash, 32U);
    received.arrived_utc = ACTOR_BASE_UTC;
    received.byte_count = body_len;
    received.product = SOURCES_HOOK_PRODUCT_INSTAGRAM;
    return actor_bench_push(SOURCES_HOOK_RECEIVED, &received, sizeof received);
}

static bool inbox_ig_actor_open(const char *body, const char *recipient_id, uint8_t out_thread[16]) {
    uint8_t id_hash[32];
    uint32_t id_len = 0U;
    if (!actor_bench_open_fresh()) return false;
    if (!inbox_ig_actor_set_hook_settings()) return false;
    if (!inbox_ig_actor_deliver(body)) return false;
    if (actor_bench_messages_state()->message_count != 1U) return false;
    memcpy(out_thread, actor_bench_messages_state()->messages[0].thread_id, 16U);
    return actor_bench_put_blob(recipient_id, id_hash, &id_len);
}

static bool inbox_ig_actor_reply(const uint8_t thread_id[16], uint8_t nonce, const char *text,
                                 uint8_t out_reply[16]) {
    uint8_t text_hash[32];
    actor_draft_spec spec = {.thread_id = thread_id, .nonce_tag = nonce, .author_kind = 1, .text = text};
    return actor_bench_draft(&spec, out_reply, text_hash) && actor_bench_approve(out_reply, text_hash);
}

static void inbox_ig_actor_script(actor_twin_state *twin, https_outcome outcome, uint16_t status,
                                  const char *body) {
    twin->reply_scripts[0] = (actor_twin_script){
        .outcome = outcome, .status = status, .exchanged = 1U, .body = body};
    twin->reply_script_count = 1U;
}

static void inbox_ig_actor_check_wire(ctest_t *test, const char *path, const char *expect_body) {
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_method, "POST");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_host, "graph.facebook.com");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_path, path);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_type, "application/x-www-form-urlencoded");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_body, expect_body);
}

static void inbox_ig_actor_check_auth_state(ctest_t *test, const uint8_t reply_id[16]) {
    CHECK(test, strncmp(actor_bench_twin()->last_reply_auth, "Bearer ", 7U) == 0);
    CHECK(test, strlen(actor_bench_twin()->last_reply_auth) > 7U);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 4);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 3);
}

static void inbox_ig_actor_check_hidden(ctest_t *test) {
    CHECK(test, actor_bench_log_lacks(inbox_ig_actor_comment_id));
    CHECK(test, actor_bench_log_lacks(inbox_ig_actor_guest_id));
    CHECK(test, actor_bench_log_lacks(inbox_ig_actor_account));
    CHECK(test, actor_bench_log_lacks("line1"));
    CHECK(test, actor_bench_log_lacks("{{IG_ACCESS_TOKEN}}"));
    CHECK(test, actor_bench_log_lacks("IG>"));
    CHECK(test, actor_bench_log_lacks("FAKE_ACTOR_IG_TOKEN_001"));
    CHECK(test, actor_bench_log_lacks("guest ig comment"));
    CHECK(test, actor_bench_log_lacks("guest ig dm"));
}

static void t_inbox_instagram_comment_reply_sent_once_escaped_and_hidden(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_comment_body, inbox_ig_actor_comment_id, thread_id));
    inbox_ig_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 200, inbox_ig_actor_comment_answer);
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x11U, inbox_ig_actor_text, reply_id));
    CHECK(test, actor_bench_tick(1U));
    inbox_ig_actor_check_wire(test, "/v21.0/ig_cmt_actor_01/replies", inbox_ig_actor_comment_expect_body);
    inbox_ig_actor_check_auth_state(test, reply_id);
    CHECK(test, actor_bench_tick(30U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    inbox_ig_actor_check_hidden(test);
}

static void t_inbox_instagram_message_sent_inside_window_escaped_hidden(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_dm_body, inbox_ig_actor_guest_id, thread_id));
    inbox_ig_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 200, inbox_ig_actor_dm_answer);
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x12U, inbox_ig_actor_text, reply_id));
    CHECK(test, actor_bench_tick(1U));
    inbox_ig_actor_check_wire(test, "/v21.0/me/messages", inbox_ig_actor_dm_expect_body);
    inbox_ig_actor_check_auth_state(test, reply_id);
    CHECK(test, actor_bench_tick(30U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    inbox_ig_actor_check_hidden(test);
}

static void t_inbox_instagram_message_send_at_last_second_inside_window(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_dm_body, inbox_ig_actor_guest_id, thread_id));
    inbox_ig_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 200, inbox_ig_actor_dm_answer);
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x13U, "last second reply", reply_id));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK(test, actor_bench_tick(3599U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 4);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_path, "/v21.0/me/messages");
}

static void t_inbox_instagram_message_after_window_fails_window_closed(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_dm_body, inbox_ig_actor_guest_id, thread_id));
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x14U, "after window reply", reply_id));
    CHECK(test, actor_bench_tick(3600U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 6);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, actor_bench_twin()->last_reply_body_len, 0);
}

static void t_inbox_instagram_comment_refusal_fails_once_message_open(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_comment_body, inbox_ig_actor_comment_id, thread_id));
    inbox_ig_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 400,
                          "{\"error\":{\"code\":100,\"message\":\"ig-far-secret-err\"}}");
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x15U, "Will be refused", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, actor_bench_log_lacks("ig-far-secret-err"));
}

static void t_inbox_instagram_message_refusal_fails_once_message_open(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_dm_body, inbox_ig_actor_guest_id, thread_id));
    inbox_ig_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 400,
                          "{\"error\":{\"code\":100,\"message\":\"ig-dm-secret-err\"}}");
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x16U, "Will be refused", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, actor_bench_log_lacks("ig-dm-secret-err"));
}

static void t_inbox_instagram_comment_unauthorized_fails_bad_config_without_retry(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_comment_body, inbox_ig_actor_comment_id, thread_id));
    inbox_ig_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 401,
                          "{\"error\":{\"code\":190,\"message\":\"ig-token-expired\"}}");
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x17U, "Needs new token", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, actor_bench_log_lacks("ig-token-expired"));
}

static void t_inbox_instagram_message_unauthorized_fails_bad_config_without_retry(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_dm_body, inbox_ig_actor_guest_id, thread_id));
    inbox_ig_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 401,
                          "{\"error\":{\"code\":190,\"message\":\"ig-dm-token-expired\"}}");
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x18U, "Needs new token", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, actor_bench_log_lacks("ig-dm-token-expired"));
}

static void t_inbox_instagram_comment_timeout_ends_unknown_and_never_resends(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_comment_body, inbox_ig_actor_comment_id, thread_id));
    inbox_ig_actor_script(actor_bench_twin(), HTTPS_TIMEOUT, 0, NULL);
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x19U, "IG timed out", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
}

static void t_inbox_instagram_message_timeout_ends_unknown_and_never_resends(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_dm_body, inbox_ig_actor_guest_id, thread_id));
    inbox_ig_actor_script(actor_bench_twin(), HTTPS_TIMEOUT, 0, NULL);
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x1aU, "IG DM timed out", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
}

static void t_inbox_instagram_comment_restart_in_flight_ends_unknown_without_resend(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_comment_body, inbox_ig_actor_comment_id, thread_id));
    actor_bench_twin()->pause_send = true;
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x1bU, "IG crash mid flight", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK(test, actor_bench_restart_host());
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
}

static void t_inbox_instagram_message_restart_in_flight_ends_unknown_without_resend(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_ig_actor_open(inbox_ig_actor_dm_body, inbox_ig_actor_guest_id, thread_id));
    actor_bench_twin()->pause_send = true;
    CHECK(test, inbox_ig_actor_reply(thread_id, 0x1cU, "IG DM crash mid flight", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK(test, actor_bench_restart_host());
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
}

CTEST_SUITE("inbox_instagram_actor",
            {"instagram_comment_reply_sent_once_escaped_and_hidden",
             t_inbox_instagram_comment_reply_sent_once_escaped_and_hidden},
            {"instagram_message_sent_inside_window_escaped_hidden",
             t_inbox_instagram_message_sent_inside_window_escaped_hidden},
            {"instagram_message_send_at_last_second_inside_window",
             t_inbox_instagram_message_send_at_last_second_inside_window},
            {"instagram_message_after_window_fails_window_closed",
             t_inbox_instagram_message_after_window_fails_window_closed},
            {"instagram_comment_refusal_fails_once_message_open",
             t_inbox_instagram_comment_refusal_fails_once_message_open},
            {"instagram_message_refusal_fails_once_message_open",
             t_inbox_instagram_message_refusal_fails_once_message_open},
            {"instagram_comment_unauthorized_fails_bad_config_without_retry",
             t_inbox_instagram_comment_unauthorized_fails_bad_config_without_retry},
            {"instagram_message_unauthorized_fails_bad_config_without_retry",
             t_inbox_instagram_message_unauthorized_fails_bad_config_without_retry},
            {"instagram_comment_timeout_ends_unknown_and_never_resends",
             t_inbox_instagram_comment_timeout_ends_unknown_and_never_resends},
            {"instagram_message_timeout_ends_unknown_and_never_resends",
             t_inbox_instagram_message_timeout_ends_unknown_and_never_resends},
            {"instagram_comment_restart_in_flight_ends_unknown_without_resend",
             t_inbox_instagram_comment_restart_in_flight_ends_unknown_without_resend},
            {"instagram_message_restart_in_flight_ends_unknown_without_resend",
             t_inbox_instagram_message_restart_in_flight_ends_unknown_without_resend})
