#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/tests/inbox_actor_bench.h"

static const char inbox_reviews_actor_name[] = "rv-0001";
static const char inbox_reviews_actor_poll_name[] = "accounts/100001/locations/200002/reviews/rv-fake-1";
static const char inbox_reviews_actor_poll_id[] = "rv-fake-1";
static const char inbox_reviews_actor_poll_body[] =
    "{\"reviews\":[{\"reviewId\":\"rv-fake-1\","
    "\"name\":\"accounts/100001/locations/200002/reviews/rv-fake-1\","
    "\"starRating\":\"FIVE\",\"comment\":\"guest text sentinel\","
    "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
static const char inbox_reviews_actor_hostile_text[] =
    "Hi \"team\" \\ line1\r\n{{REVIEWS_ACCESS_TOKEN}} <REVIEWS_ACCESS_TOKEN>";
static const char inbox_reviews_actor_expect_body[] =
    "{\"comment\":\""
    "Hi \\\"team\\\" \\\\ line1\\u000d\\u000a{{REVIEWS_ACCESS_TOKEN}} <REVIEWS_ACCESS_TOKEN>\"}";
static const char inbox_reviews_actor_expect_path[] =
    "/v4/accounts/100001/locations/200002/reviews/rv-fake-1/reply";

static bool inbox_reviews_actor_seed(uint8_t tag, const char *name, bool store_blob,
                                     uint8_t out_thread[16]) {
    actor_seed_spec spec = {.channel = 2, .tag = tag, .store_blob = store_blob, .chat_text = name};
    return actor_bench_set_numbers() && actor_bench_seed_thread(&spec, out_thread);
}

static bool inbox_reviews_actor_draft(const uint8_t thread_id[16], uint8_t nonce, const char *text,
                                      uint8_t out_reply[16]) {
    uint8_t text_hash[32];
    actor_draft_spec spec = {.thread_id = thread_id, .nonce_tag = nonce, .author_kind = 1, .text = text};
    return actor_bench_draft(&spec, out_reply, text_hash) && actor_bench_approve(out_reply, text_hash);
}

static void inbox_reviews_actor_script(actor_twin_state *twin, https_outcome outcome, uint16_t status,
                                       const char *body) {
    twin->reply_scripts[0] = (actor_twin_script){
        .outcome = outcome, .status = status, .exchanged = 1U, .body = body};
    twin->reply_script_count = 1U;
}

static void inbox_reviews_actor_seed_polled(ctest_t *test, uint8_t out_thread[16]) {
    sources_reviews_settings cfg = {.period_s = 3600, .cold_start_days = 7, .channel = 2};
    uint8_t id_hash[32];
    uint32_t id_len = 0U;
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_bench_put_blob(inbox_reviews_actor_poll_id, id_hash, &id_len));
    CHECK_EQ_U64(test, id_len, 9);
    CHECK(test, actor_bench_set_numbers());
    CHECK(test, actor_bench_push(SOURCES_REVIEWS_SETTINGS, &cfg, sizeof cfg));
    actor_bench_twin()->review_poll_body = inbox_reviews_actor_poll_body;
    CHECK(test, actor_bench_tick(0U));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->review_poll_calls, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->message_count, 1);
    memcpy(out_thread, actor_bench_messages_state()->messages[0].thread_id, 16);
}

static void inbox_reviews_actor_check_polled_reply(ctest_t *test, const uint8_t reply_id[16]) {
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_method, "PUT");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_host, "mybusiness.googleapis.com");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_path, inbox_reviews_actor_expect_path);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_type, "application/json");
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_body, inbox_reviews_actor_expect_body);
    CHECK(test, strstr(actor_bench_twin()->last_reply_auth, "Bearer ") == actor_bench_twin()->last_reply_auth);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 4);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 3);
    CHECK(test, actor_bench_tick(30U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, actor_bench_log_lacks(inbox_reviews_actor_poll_name));
    CHECK(test, actor_bench_log_lacks(inbox_reviews_actor_poll_id));
    CHECK(test, actor_bench_log_lacks("guest text sentinel"));
    CHECK(test, actor_bench_log_lacks("Hi \\\"team\\\""));
    CHECK(test, actor_bench_log_lacks("line1"));
    CHECK(test, actor_bench_log_lacks("{{REVIEWS_ACCESS_TOKEN}}"));
    CHECK(test, actor_bench_log_lacks("FAKE_REVIEWS_ACCESS_TOKEN_001"));
}

static void t_reviews_actor_polled_reply_sent_once_escaped_and_hidden(ctest_t *test) {
    uint8_t reply_id[16];
    uint8_t thread_id[16];
    inbox_reviews_actor_seed_polled(test, thread_id);
    CHECK(test, inbox_reviews_actor_draft(thread_id, 0x21U, inbox_reviews_actor_hostile_text, reply_id));
    CHECK(test, actor_bench_tick(1U));
    inbox_reviews_actor_check_polled_reply(test, reply_id);
}

static void t_reviews_actor_withdrawn_reply_not_sent(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    mail_reply_withdraw withdraw = {.person = 1};
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, inbox_reviews_actor_seed(0x12U, inbox_reviews_actor_name, true, thread_id));
    actor_bench_twin()->pause_send_wanted = true;
    CHECK(test, inbox_reviews_actor_draft(thread_id, 0x22U, "Withdraw review reply", reply_id));
    memcpy(withdraw.reply_id, reply_id, 16);
    CHECK(test, actor_bench_push(MAIL_REPLY_WITHDRAW, &withdraw, sizeof withdraw));
    actor_bench_twin()->pause_send_wanted = false;
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 7);
}

static void t_reviews_actor_erased_thread_not_sent(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    uint8_t text_hash[32];
    actor_draft_spec spec = {.thread_id = thread_id, .nonce_tag = 0x24U, .author_kind = 1,
                             .text = "Erase review reply"};
    mail_thread_erased erased = {.person = 1};
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, inbox_reviews_actor_seed(0x13U, inbox_reviews_actor_name, true, thread_id));
    CHECK(test, actor_bench_draft(&spec, reply_id, text_hash));
    memcpy(erased.thread_id, thread_id, 16);
    CHECK(test, actor_bench_push(MAIL_THREAD_ERASED, &erased, sizeof erased));
    CHECK(test, actor_bench_approve(reply_id, text_hash));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state != 4);
}

static void t_reviews_actor_refusal_fails_once_message_open(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    inbox_reviews_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 400,
                               "{\"error\":{\"code\":400,\"message\":\"far-secret-review-err\"}}");
    CHECK(test, inbox_reviews_actor_seed(0x15U, inbox_reviews_actor_name, true, thread_id));
    CHECK(test, inbox_reviews_actor_draft(thread_id, 0x26U, "Will be refused", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK(test, actor_bench_log_lacks("far-secret-review-err"));
}

static void t_reviews_actor_second_unauthorized_fails_bad_config_without_retry(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    inbox_reviews_actor_script(actor_bench_twin(), HTTPS_ANSWERED, 401,
                               "{\"error\":{\"code\":401,\"message\":\"token expired\"}}");
    actor_bench_twin()->reply_scripts[1] = actor_bench_twin()->reply_scripts[0];
    actor_bench_twin()->reply_script_count = 2U;
    CHECK(test, inbox_reviews_actor_seed(0x16U, inbox_reviews_actor_name, true, thread_id));
    CHECK(test, inbox_reviews_actor_draft(thread_id, 0x27U, "Needs new token", reply_id));
    for (uint32_t second = 0U; second < 4U; second++) CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 1);
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 2);
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 2);
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 1);
    CHECK(test, actor_bench_log_lacks("token expired"));
}

static void t_reviews_actor_timeout_ends_unknown_and_never_resends(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    inbox_reviews_actor_script(actor_bench_twin(), HTTPS_TIMEOUT, 0, NULL);
    CHECK(test, inbox_reviews_actor_seed(0x17U, inbox_reviews_actor_name, true, thread_id));
    CHECK(test, inbox_reviews_actor_draft(thread_id, 0x28U, "Review timed out", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 3);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
}

static void t_reviews_actor_restart_in_flight_ends_unknown_without_resend(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, inbox_reviews_actor_seed(0x18U, inbox_reviews_actor_name, true, thread_id));
    actor_bench_twin()->pause_send = true;
    CHECK(test, inbox_reviews_actor_draft(thread_id, 0x29U, "Review crash mid flight", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK(test, actor_bench_restart_host());
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 6);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->unknown_reason, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->messages[0].state, 1);
}

static void t_reviews_actor_messenger_thread_still_goes_to_messenger(ctest_t *test) {
    actor_seed_spec spec = {.channel = 1, .tag = 0x1aU, .store_blob = true, .chat_text = "55123456789"};
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_bench_seed_thread(&spec, thread_id));
    CHECK(test, inbox_reviews_actor_draft(thread_id, 0x2aU, "Still messenger", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->send_calls, 1);
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_STR(test, actor_bench_twin()->last_host, "api.telegram.org");
    CHECK(test, strstr(actor_bench_twin()->last_path, "/sendMessage") != NULL);
    CHECK_EQ_STR(test, actor_bench_twin()->last_body,
                 "{\"chat_id\":\"55123456789\",\"text\":\"Still messenger\"}");
}

static void inbox_reviews_actor_bad_id_case(ctest_t *test, uint8_t tag, const char *bad_id) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, inbox_reviews_actor_seed(tag, bad_id, true, thread_id));
    CHECK(test, inbox_reviews_actor_draft(thread_id, tag, "Bad id reply", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
}

static void t_reviews_actor_bad_segment_ids_never_reach_far_side(ctest_t *test) {
    inbox_reviews_actor_bad_id_case(test, 0x31U, "rv/bad");
    inbox_reviews_actor_bad_id_case(test, 0x32U, "rv%2Fbad");
}

static char inbox_reviews_actor_long_id[201];
static char inbox_reviews_actor_long_body[768];
static char inbox_reviews_actor_long_text[4098];

static void inbox_reviews_actor_fill_long_id(void) {
    memset(inbox_reviews_actor_long_id, 'a', 200U);
    inbox_reviews_actor_long_id[200] = '\0';
}

static void inbox_reviews_actor_build_long_body(void) {
    static const char prefix[] = "{\"reviews\":[{\"reviewId\":\"";
    static const char middle[] = "\",\"name\":\"accounts/100001/locations/200002/reviews/";
    static const char suffix[] = "\",\"starRating\":\"FIVE\",\"comment\":\"long id\","
                                 "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    size_t cursor = 0U;
    size_t id_len = strlen(inbox_reviews_actor_long_id);
    size_t len = strlen(prefix);
    memcpy(inbox_reviews_actor_long_body + cursor, prefix, len);
    cursor += len;
    memcpy(inbox_reviews_actor_long_body + cursor, inbox_reviews_actor_long_id, id_len);
    cursor += id_len;
    len = strlen(middle);
    memcpy(inbox_reviews_actor_long_body + cursor, middle, len);
    cursor += len;
    memcpy(inbox_reviews_actor_long_body + cursor, inbox_reviews_actor_long_id, id_len);
    cursor += id_len;
    memcpy(inbox_reviews_actor_long_body + cursor, suffix, strlen(suffix) + 1U);
}

static void t_reviews_actor_200_byte_review_id_never_reaches_far_side(ctest_t *test) {
    sources_reviews_settings cfg = {.period_s = 3600, .cold_start_days = 7, .channel = 2};
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    inbox_reviews_actor_fill_long_id();
    inbox_reviews_actor_build_long_body();
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, actor_bench_set_numbers());
    CHECK(test, actor_bench_push(SOURCES_REVIEWS_SETTINGS, &cfg, sizeof cfg));
    actor_bench_twin()->review_poll_body = inbox_reviews_actor_long_body;
    CHECK(test, actor_bench_tick(0U));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_messages_state()->message_count, 1);
    memcpy(thread_id, actor_bench_messages_state()->messages[0].thread_id, 16);
    CHECK(test, inbox_reviews_actor_draft(thread_id, 0x33U, "Long id reply", reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
}

static void inbox_reviews_actor_fill_long_text(void) {
    memset(inbox_reviews_actor_long_text, 'a', 4097U);
    inbox_reviews_actor_long_text[4097] = '\0';
}

static void t_reviews_actor_text_over_4096_fails_too_long_before_call(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t reply_id[16];
    inbox_reviews_actor_fill_long_text();
    CHECK(test, actor_bench_open_fresh());
    CHECK(test, inbox_reviews_actor_seed(0x34U, inbox_reviews_actor_name, true, thread_id));
    CHECK(test, inbox_reviews_actor_draft(thread_id, 0x35U, inbox_reviews_actor_long_text, reply_id));
    CHECK(test, actor_bench_tick(1U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->state, 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), reply_id)->fail_reason, 5);
}

CTEST_SUITE("inbox_reviews_actor",
            {"polled_reply_sent_once_escaped_and_hidden",
             t_reviews_actor_polled_reply_sent_once_escaped_and_hidden},
            {"withdrawn_reply_not_sent", t_reviews_actor_withdrawn_reply_not_sent},
            {"erased_thread_not_sent", t_reviews_actor_erased_thread_not_sent},
            {"refusal_fails_once_message_open", t_reviews_actor_refusal_fails_once_message_open},
            {"second_unauthorized_fails_bad_config_without_retry",
             t_reviews_actor_second_unauthorized_fails_bad_config_without_retry},
            {"timeout_ends_unknown_and_never_resends",
             t_reviews_actor_timeout_ends_unknown_and_never_resends},
            {"restart_in_flight_ends_unknown_without_resend",
             t_reviews_actor_restart_in_flight_ends_unknown_without_resend},
            {"messenger_thread_still_goes_to_messenger",
             t_reviews_actor_messenger_thread_still_goes_to_messenger},
            {"bad_segment_ids_never_reach_far_side",
             t_reviews_actor_bad_segment_ids_never_reach_far_side},
            {"200_byte_review_id_never_reaches_far_side",
             t_reviews_actor_200_byte_review_id_never_reaches_far_side},
            {"text_over_4096_fails_too_long_before_call",
             t_reviews_actor_text_over_4096_fails_too_long_before_call})
