#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/system/tests/inbox_actor_bench.h"

static const char inbox_dm_actor_account[] = "hook_dm_actor_acct_01";
static const char inbox_dm_actor_guest[] = "hook_dm_actor_guest_01";
static const char inbox_dm_actor_body[] =
    "{\"object\":\"page\",\"entry\":[{\"id\":\"hook_dm_actor_acct_01\",\"time\":1769939990,"
    "\"messaging\":[{\"sender\":{\"id\":\"hook_dm_actor_guest_01\"},"
    "\"recipient\":{\"id\":\"hook_dm_actor_acct_01\"},\"timestamp\":1769940000000,"
    "\"message\":{\"mid\":\"mid_dm_actor_001\",\"text\":\"guest dm text\"}}]}]}";
static const char inbox_dm_actor_text[] = "Hi \"team\" \\ line1\r\n{{FACEBOOK_PAGE_TOKEN}} <PAGE>";
static const char inbox_dm_actor_expect_body[] =
    "recipient=%7B%22id%22%3A%22hook_dm_actor_guest_01%22%7D&messaging_type=RESPONSE&message="
    "Hi%20%22team%22%20%5C%20line1%0D%0A%7B%7BFACEBOOK_PAGE_TOKEN%7D%7D%20%3CPAGE%3E";
static const char inbox_dm_actor_ok_answer[] =
    "{\"recipient_id\":\"hook_dm_actor_guest_01\",\"message_id\":\"m_page_reply_7001\"}";

static bool inbox_dm_actor_set_hook_settings(void) {
    unsigned char room[sizeof(sources_hook_settings) + sizeof(sources_hook_account)];
    sources_hook_settings settings = {.dm_window_s = 3600, .comment_window_s = 3600, .account_count = 1};
    sources_hook_account account = {.product = SOURCES_HOOK_PRODUCT_PAGE};
    if (!hooks_in_account_hash(core_str_from_cstr(inbox_dm_actor_account), account.account_hash)) return false;
    memcpy(room, &settings, sizeof settings);
    memcpy(room + sizeof settings, &account, sizeof account);
    return actor_bench_push(SOURCES_HOOK_SETTINGS, room, sizeof room);
}

static bool inbox_dm_actor_deliver(void) {
    uint8_t body_hash[32];
    uint32_t body_len = 0U;
    sources_hook_received received;
    if (!actor_bench_put_blob(inbox_dm_actor_body, body_hash, &body_len)) return false;
    memset(&received, 0, sizeof received);
    memcpy(received.blob_hash, body_hash, 32U);
    received.arrived_utc = ACTOR_BASE_UTC;
    received.byte_count = body_len;
    received.product = SOURCES_HOOK_PRODUCT_PAGE;
    return actor_bench_push(SOURCES_HOOK_RECEIVED, &received, sizeof received);
}

static bool inbox_dm_actor_open(uint8_t out_thread[16]) {
    uint8_t guest_hash[32];
    uint32_t guest_len = 0U;
    if (!actor_bench_open_fresh()) return false;
    if (!inbox_dm_actor_set_hook_settings()) return false;
    if (!inbox_dm_actor_deliver()) return false;
    if (actor_bench_messages_state()->message_count != 1U) return false;
    memcpy(out_thread, actor_bench_messages_state()->messages[0].thread_id, 16U);
    return actor_bench_put_blob(inbox_dm_actor_guest, guest_hash, &guest_len);
}

static bool inbox_dm_actor_reply(const uint8_t thread_id[16], uint8_t nonce, const char *text,
                                 uint8_t out_reply[16]) {
    uint8_t text_hash[32];
    actor_draft_spec spec = {.thread_id = thread_id, .nonce_tag = nonce, .author_kind = 1, .text = text};
    return actor_bench_draft(&spec, out_reply, text_hash) && actor_bench_approve(out_reply, text_hash);
}

static void inbox_dm_actor_script(actor_twin_state *twin, https_outcome outcome, uint16_t status,
                                  const char *body) {
    twin->reply_scripts[0] = (actor_twin_script){
        .outcome = outcome, .status = status, .exchanged = 1U, .body = body};
    twin->reply_script_count = 1U;
}

static void inbox_dm_actor_check_sent_wire(ctest_t *test) {
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_method, "POST");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_host, "graph.facebook.com");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_path, "/v21.0/me/messages");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_type, "application/x-www-form-urlencoded");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_body, inbox_dm_actor_expect_body);
}

static void inbox_dm_actor_check_hidden(ctest_t *test) {
    CHECK(test, actor_bench_log_lacks(inbox_dm_actor_guest));
    CHECK(test, actor_bench_log_lacks("line1"));
    CHECK(test, actor_bench_log_lacks("{{FACEBOOK_PAGE_TOKEN}}"));
    CHECK(test, actor_bench_log_lacks("PAGE>"));
    CHECK(test, actor_bench_log_lacks(inbox_dm_actor_account));
    CHECK(test, actor_bench_log_lacks("FAKE_ACTOR_PAGE_TOKEN_001"));
}

static void t_page_dm_reply_sent_once_inside_window_escaped_and_hidden(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_dm_actor_open(thread_id));
    inbox_dm_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 200, inbox_dm_actor_ok_answer);
    CHECK(test, inbox_dm_actor_reply(thread_id, 0x11U, inbox_dm_actor_text, reply_id));
    CHECK(test, actor_bench_tick(1U));
    inbox_dm_actor_check_sent_wire(test);
    CHECK(test, strncmp(actor_bench_twin()->last_reply_auth, "Bearer ", 7U) == 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 4);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 3);
    CHECK(test, actor_bench_tick(30U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    inbox_dm_actor_check_hidden(test);
}

static void t_page_dm_send_at_last_second_inside_window(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_dm_actor_open(thread_id));
    inbox_dm_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 200, inbox_dm_actor_ok_answer);
    CHECK(test, inbox_dm_actor_reply(thread_id, 0x12U, "last second reply", reply_id));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK(test, actor_bench_tick(3599U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 4);
}

static void t_page_dm_send_one_second_after_window_fails_window_closed(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_dm_actor_open(thread_id));
    CHECK(test, inbox_dm_actor_reply(thread_id, 0x13U, "after window reply", reply_id));
    CHECK(test, actor_bench_tick(3600U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 6);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
}

static void t_page_dm_refusal_fails_once_message_open(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_dm_actor_open(thread_id));
    inbox_dm_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 400,
                          "{\"error\":{\"code\":100,\"message\":\"dm-far-secret-err\"}}");
    CHECK(test, inbox_dm_actor_reply(thread_id, 0x14U, "Will be refused", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, actor_bench_log_lacks("dm-far-secret-err"));
}

static void t_page_dm_unauthorized_fails_bad_config_without_retry(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_dm_actor_open(thread_id));
    inbox_dm_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 401,
                          "{\"error\":{\"code\":190,\"message\":\"dm-token-expired\"}}");
    CHECK(test, inbox_dm_actor_reply(thread_id, 0x15U, "Needs new token", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, actor_bench_log_lacks("dm-token-expired"));
}

static void t_page_dm_timeout_ends_unknown_and_never_resends(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_dm_actor_open(thread_id));
    inbox_dm_actor_script(actor_bench_twin(), HTTPS_TIMEOUT, 0, NULL);
    CHECK(test, inbox_dm_actor_reply(thread_id, 0x16U, "DM timed out", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
}

static void t_page_dm_restart_in_flight_ends_unknown_without_resend(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, inbox_dm_actor_open(thread_id));
    actor_bench_twin()->pause_send = true;
    CHECK(test, inbox_dm_actor_reply(thread_id, 0x17U, "DM crash mid flight", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK(test, actor_bench_restart_host());
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
}

CTEST_SUITE("inbox_dm_actor",
            {"page_dm_reply_sent_once_inside_window_escaped_and_hidden",
             t_page_dm_reply_sent_once_inside_window_escaped_and_hidden},
            {"page_dm_send_at_last_second_inside_window",
             t_page_dm_send_at_last_second_inside_window},
            {"page_dm_send_one_second_after_window_fails_window_closed",
             t_page_dm_send_one_second_after_window_fails_window_closed},
            {"page_dm_refusal_fails_once_message_open", t_page_dm_refusal_fails_once_message_open},
            {"page_dm_unauthorized_fails_bad_config_without_retry",
             t_page_dm_unauthorized_fails_bad_config_without_retry},
            {"page_dm_timeout_ends_unknown_and_never_resends",
             t_page_dm_timeout_ends_unknown_and_never_resends},
            {"page_dm_restart_in_flight_ends_unknown_without_resend",
             t_page_dm_restart_in_flight_ends_unknown_without_resend})
