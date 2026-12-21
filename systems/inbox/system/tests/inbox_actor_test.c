#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/tests/inbox_actor_bench.h"

static bool actor_test_seed_tg(uint8_t tag, const char *chat_text, bool store_blob, uint8_t out_thread[16]) {
    actor_seed_spec spec = {.channel = 1, .tag = tag, .store_blob = store_blob, .chat_text = chat_text};
    return actor_bench_seed_thread(&spec, out_thread);
}

static bool actor_test_draft_text(const uint8_t thread_id[16], uint8_t nonce, const char *text,
                                  uint8_t out_reply[16]) {
    uint8_t text_hash[32];
    actor_draft_spec spec = {.thread_id = thread_id, .nonce_tag = nonce, .author_kind = 1, .text = text};
    return actor_bench_draft(&spec, out_reply, text_hash) && actor_bench_approve(out_reply, text_hash);
}

static void t_actor_sends_hostile_text_from_blobs_and_hides_secrets(ctest_t *test) {
    const char *reply_text = "Hi \"team\" \\ line1\r\n{{TELEGRAM_BOT_TOKEN}} /bot<TELEGRAM_BOT_TOKEN>";
    const char *expect_body = "{\"chat_id\":\"55123456789\",\"text\":\"Hi \\\"team\\\" \\\\ line1\\u000d\\u000a"
                              "{{TELEGRAM_BOT_TOKEN}} /bot<TELEGRAM_BOT_TOKEN>\"}";
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_test_seed_tg(0x11U, "55123456789", true, thread_id));
    CHECK(test, actor_test_draft_text(thread_id, 0x21U, reply_text, reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
    CHECK_EQ_STR(test, actor_bench_twin()->last_method, "POST");
    CHECK_EQ_STR(test, actor_bench_twin()->last_host, "api.telegram.org");
    CHECK_EQ_STR(test, actor_bench_twin()->last_path, "/bot000000:FAKE_ACTOR_BOT_TOKEN_001/sendMessage");
    CHECK_EQ_STR(test, actor_bench_twin()->last_type, "application/json");
    CHECK(test, strstr(actor_bench_twin()->last_body, "parse_mode") == NULL);
    CHECK_EQ_STR(test, actor_bench_twin()->last_body, expect_body);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 4);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 3);
    CHECK(test, actor_bench_tick(30U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
    CHECK(test, actor_bench_log_lacks("55123456789"));
    CHECK(test, actor_bench_log_lacks("FAKE_ACTOR_BOT_TOKEN_001"));
    CHECK(test, actor_bench_log_lacks("line1"));
}

static bool actor_test_poll_one_chat(void) {
    sources_settings_set cfg = {.period_s = 10, .timeout_s = 1, .limit = 5, .channel = 1};
    sources_chat_change allow = {.channel = 1};
    actor_bench_twin()->poll_body = "{\"ok\":true,\"result\":[{\"update_id\":1,\"message\":{\"message_id\":50,"
                                    "\"date\":1769940000,\"chat\":{\"id\":55123456789,\"type\":\"private\"},"
                                    "\"from\":{\"id\":55123456789},\"text\":\"hello\"}}]}";
    if (!telegram_in_chat_hash(55123456789LL, allow.chat_hash)) return false;
    if (!actor_bench_push(SOURCES_CHAT_ADDED, &allow, sizeof allow)) return false;
    if (!actor_bench_push(SOURCES_SETTINGS_SET, &cfg, sizeof cfg)) return false;
    return actor_bench_tick(15U) && actor_bench_tick(1U);
}

static void t_actor_full_telegram_in_to_send_chain(ctest_t *test) {
    uint8_t chat_blob[32];
    uint8_t reply_id[16];
    uint8_t thread_id[16];
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_test_poll_one_chat());
    CHECK_EQ_U64(test, actor_bench_twin()->poll_calls, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->message_count, 1);
    CHECK(test, actor_bench_put_blob("55123456789", chat_blob, NULL));
    memcpy(thread_id, actor_bench_messages_state()->messages[0].thread_id, 16);
    CHECK(test, actor_test_draft_text(thread_id, 0x31U, "Reply from chain", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
    CHECK_EQ_STR(test, actor_bench_twin()->last_body, "{\"chat_id\":\"55123456789\",\"text\":\"Reply from chain\"}");
    CHECK(test, actor_bench_log_lacks("55123456789"));
    CHECK(test, actor_bench_log_lacks("Reply from chain"));
}

static void t_actor_withdrawn_reply_not_sent(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    mail_reply_withdraw withdraw_req = {.person = 1};
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_test_seed_tg(0x12U, "55123456789", true, thread_id));
    actor_bench_twin()->pause_send_wanted = true;
    CHECK(test, actor_test_draft_text(thread_id, 0x22U, "Withdraw me", reply_id));
    memcpy(withdraw_req.reply_id, reply_id, 16);
    CHECK(test, actor_bench_push(MAIL_REPLY_WITHDRAW, &withdraw_req, sizeof withdraw_req));
    actor_bench_twin()->pause_send_wanted = false;
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 7);
}

static void t_actor_edited_reply_not_sent(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    uint8_t edit_hash[32];
    mail_reply_edit edit_req = {.author_kind = 1, .person = 1};
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_test_seed_tg(0x12U, "55123456789", true, thread_id));
    actor_bench_twin()->pause_send_wanted = true;
    CHECK(test, actor_test_draft_text(thread_id, 0x23U, "Edit me", reply_id));
    CHECK(test, actor_bench_put_blob("Edited text", edit_hash, &edit_req.text_bytes));
    memcpy(edit_req.reply_id, reply_id, 16);
    memcpy(edit_req.text_hash, edit_hash, 32);
    CHECK(test, actor_bench_push(MAIL_REPLY_EDIT, &edit_req, sizeof edit_req));
    actor_bench_twin()->pause_send_wanted = false;
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 1);
}

static void t_actor_erased_thread_and_missing_blob_not_sent(ctest_t *test) {
    uint8_t thread_a[16];
    uint8_t thread_b[16];
    uint8_t reply_a[16];
    uint8_t reply_b[16];
    uint8_t hash_a[32];
    actor_draft_spec spec_a = {.thread_id = thread_a, .nonce_tag = 0x24U, .author_kind = 1, .text = "Erase first"};
    mail_thread_erased erased = {.person = 1};
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_test_seed_tg(0x13U, "55123456789", true, thread_a));
    CHECK(test, actor_bench_draft(&spec_a, reply_a, hash_a));
    memcpy(erased.thread_id, thread_a, 16);
    CHECK(test, actor_bench_push(MAIL_THREAD_ERASED, &erased, sizeof erased));
    CHECK(test, actor_bench_approve(reply_a, hash_a));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 0);
    CHECK(test, actor_test_seed_tg(0x14U, "55987654321", false, thread_b));
    CHECK(test, actor_test_draft_text(thread_b, 0x25U, "Missing rec blob", reply_b));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_b)->state, 5);
}

static void t_actor_refusal_leaves_message_open_and_no_retry(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    actor_bench_twin()->send_scripts[0] = (actor_twin_script){
        .outcome = HTTPS_ANSWERED, .status = 400, .exchanged = 1,
        .body = "{\"ok\":false,\"error_code\":400,\"description\":\"far-secret-err\"}"};
    actor_bench_twin()->send_script_count = 1U;
    CHECK(test, actor_test_seed_tg(0x15U, "55123456789", true, thread_id));
    CHECK(test, actor_test_draft_text(thread_id, 0x26U, "Will be refused", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
    CHECK(test, actor_bench_log_lacks("far-secret-err"));
}

static bool actor_test_tick_n(uint32_t count) {
    for (uint32_t idx = 0U; idx < count; idx++) {
        if (!actor_bench_tick(1U)) return false;
    }
    return true;
}

static void t_actor_429_retries_bounded_to_three(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    actor_twin_script limited = {.outcome = HTTPS_ANSWERED, .status = 429, .exchanged = 1,
                                 .retry_after_s = 5,
                                 .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":5}}"};
    CHECK(test, actor_bench_open_fresh());
    actor_bench_twin()->send_scripts[0] = limited;
    actor_bench_twin()->send_scripts[1] = limited;
    actor_bench_twin()->send_scripts[2] = limited;
    actor_bench_twin()->send_script_count = 3U;
    CHECK(test, actor_test_seed_tg(0x16U, "55123456789", true, thread_id));
    CHECK(test, actor_test_draft_text(thread_id, 0x27U, "Rate limited", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
    CHECK(test, actor_test_tick_n(6U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 2);
    CHECK(test, actor_test_tick_n(6U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 3);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 3);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
}

static void t_actor_timeout_ends_unknown_and_never_resends(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    actor_bench_twin()->send_scripts[0] = (actor_twin_script){.outcome = HTTPS_TIMEOUT, .status = 0, .exchanged = 1};
    actor_bench_twin()->send_script_count = 1U;
    CHECK(test, actor_test_seed_tg(0x17U, "55123456789", true, thread_id));
    CHECK(test, actor_test_draft_text(thread_id, 0x28U, "Timed out", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
}

static void t_actor_restart_in_flight_ends_unknown_without_resend(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_test_seed_tg(0x18U, "55123456789", true, thread_id));
    actor_bench_twin()->pause_send = true;
    CHECK(test, actor_test_draft_text(thread_id, 0x29U, "Crash mid flight", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 0);
    CHECK(test, actor_bench_restart_host());
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
}

static void t_actor_other_channel_not_supported_stays_approved(ctest_t *test) {
    actor_seed_spec spec = {.channel = 7, .tag = 0x19U, .store_blob = false, .chat_text = NULL};
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_bench_seed_thread(&spec, thread_id));
    CHECK(test, actor_test_draft_text(thread_id, 0x2aU, "Notification mail reply", reply_id));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 2);
    CHECK(test, mail_replies_in_flight(actor_bench_replies_state(), thread_id) == NULL);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
}

static void t_actor_model_draft_preserves_disclosure_and_sends(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    uint8_t text_hash[32];
    actor_draft_spec spec = {.thread_id = thread_id, .nonce_tag = 0x2bU, .author_kind = 2, .text = "Automated reply"};
    const mail_reply_slot *slot;
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_test_seed_tg(0x1aU, "55123456789", true, thread_id));
    CHECK(test, actor_bench_draft(&spec, reply_id, text_hash));
    CHECK(test, actor_bench_approve(reply_id, text_hash));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
    slot = mail_replies_find(actor_bench_replies_state(), reply_id);
    CHECK(test, slot != NULL);
    CHECK_EQ_U64(test, slot->state, 4);
    CHECK_EQ_U64(test, slot->disclosure, 1);
    CHECK_EQ_U64(test, slot->model_drafted, 1);
}

CTEST_SUITE("inbox_actor",
            {"sends_hostile_text_from_blobs_and_hides_secrets",
             t_actor_sends_hostile_text_from_blobs_and_hides_secrets},
            {"full_telegram_in_to_send_chain", t_actor_full_telegram_in_to_send_chain},
            {"withdrawn_reply_not_sent", t_actor_withdrawn_reply_not_sent},
            {"edited_reply_not_sent", t_actor_edited_reply_not_sent},
            {"erased_thread_and_missing_blob_not_sent", t_actor_erased_thread_and_missing_blob_not_sent},
            {"refusal_leaves_message_open_and_no_retry", t_actor_refusal_leaves_message_open_and_no_retry},
            {"429_retries_bounded_to_three", t_actor_429_retries_bounded_to_three},
            {"timeout_ends_unknown_and_never_resends", t_actor_timeout_ends_unknown_and_never_resends},
            {"restart_in_flight_ends_unknown_without_resend",
             t_actor_restart_in_flight_ends_unknown_without_resend},
            {"other_channel_not_supported_stays_approved", t_actor_other_channel_not_supported_stays_approved},
            {"model_draft_preserves_disclosure_and_sends", t_actor_model_draft_preserves_disclosure_and_sends})
