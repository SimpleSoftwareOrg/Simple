#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static const uint32_t INBOX_RRET_DAY = 86400U;
static inbox_bench inbox_rret_bench;
static evwire_report inbox_rret_report;
static char inbox_rret_args[320];
static char inbox_rret_reply[2048];
static char inbox_rret_body[512];

static bool inbox_rret_call(uint32_t person, uint16_t tool, const char *args) {
    inbox_bench_mail_req req = {.caller = 1, .person = person, .tool = tool, .args_json = args};
    return inbox_bench_mail_call(&inbox_rret_bench, &req);
}

static bool inbox_rret_open(void) {
    static const inbox_bench_hook_account accts[] = {{.product = 1, .account_id = "acct_rret_test"}};
    static const inbox_bench_hook_cfg cfg = {
        .dm_window_s = 0, .comment_window_s = 0, .accounts = accts, .count = 1};
    if (!inbox_bench_open(&inbox_rret_bench, EVWIRE_STRICT, &inbox_rret_report)) return false;
    if (!inbox_bench_start(&inbox_rret_bench)) return false;
    if (!inbox_bench_set_hook_settings(&inbox_rret_bench, &cfg)) return false;
    if (!inbox_bench_seed_owner(&inbox_rret_bench, "owner-rret@example.invalid")) return false;
    if (!inbox_bench_add_person(&inbox_rret_bench, 1, "Owner Rret", "owner-rret@example.invalid")) return false;
    return inbox_bench_enable_sources(&inbox_rret_bench);
}

static bool inbox_rret_deliver_dm(const char *mid, const char *sender, const char *text) {
    inbox_bench_hook_spec spec = {.body = inbox_rret_body, .product = 1, .store_blob = 1};
    ports_wall_time_t now = {0};
    (void)simclock_wall_now(&inbox_rret_bench.clock, &now);
    snprintf(inbox_rret_body, sizeof inbox_rret_body,
             "{\"object\":\"page\",\"entry\":[{\"id\":\"acct_rret_test\",\"time\":%lld,"
             "\"messaging\":[{\"sender\":{\"id\":\"%s\"},\"recipient\":{\"id\":\"acct_rret_test\"},"
             "\"timestamp\":%lld,\"message\":{\"mid\":\"%s\",\"text\":\"%s\"}}]}]}",
             (long long)now.sec, sender, (long long)now.sec * 1000LL, mid, text);
    return inbox_bench_deliver_hook(&inbox_rret_bench, &spec);
}

static bool inbox_rret_draft_args(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_tag,
                                  uint8_t hash_tag, uint8_t out_reply_id[MAIL_ID_BYTES]) {
    uint8_t nonce[MAIL_ID_BYTES];
    uint8_t hash[MAIL_HASH_BYTES];
    char th_hex[33];
    char nonce_hex[33];
    char hash_hex[65];
    memset(nonce, nonce_tag, sizeof nonce);
    memset(hash, hash_tag, sizeof hash);
    inbox_bench_hex(thread_id, MAIL_ID_BYTES, th_hex);
    inbox_bench_hex(nonce, MAIL_ID_BYTES, nonce_hex);
    inbox_bench_hex(hash, MAIL_HASH_BYTES, hash_hex);
    snprintf(inbox_rret_args, sizeof inbox_rret_args,
             "{\"thread_id\":\"%s\",\"nonce\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":42}}",
             th_hex, nonce_hex, hash_hex);
    return mail_replies_derive_id(thread_id, nonce, out_reply_id);
}

static void inbox_rret_rewrite_args(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t hash_tag) {
    uint8_t hash[MAIL_HASH_BYTES];
    char rep_hex[33];
    char hash_hex[65];
    memset(hash, hash_tag, sizeof hash);
    inbox_bench_hex(reply_id, MAIL_ID_BYTES, rep_hex);
    inbox_bench_hex(hash, MAIL_HASH_BYTES, hash_hex);
    snprintf(inbox_rret_args, sizeof inbox_rret_args,
             "{\"reply_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":50}}", rep_hex, hash_hex);
}

static void inbox_rret_approve_args(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t hash_tag, uint32_t rev) {
    uint8_t hash[MAIL_HASH_BYTES];
    char rep_hex[33];
    char hash_hex[65];
    memset(hash, hash_tag, sizeof hash);
    inbox_bench_hex(reply_id, MAIL_ID_BYTES, rep_hex);
    inbox_bench_hex(hash, MAIL_HASH_BYTES, hash_hex);
    snprintf(inbox_rret_args, sizeof inbox_rret_args,
             "{\"reply_id\":\"%s\",\"expected_hash\":\"%s\",\"revision\":%u}", rep_hex, hash_hex, rev);
}

static void inbox_rret_id_args(const char *key, const uint8_t value[MAIL_ID_BYTES]) {
    char hex[33];
    inbox_bench_hex(value, MAIL_ID_BYTES, hex);
    snprintf(inbox_rret_args, sizeof inbox_rret_args, "{\"%s\":\"%s\"}", key, hex);
}

static bool inbox_rret_get_text(const uint8_t thread_id[MAIL_ID_BYTES], call_reply *out_fixed) {
    inbox_rret_id_args("thread_id", thread_id);
    if (!inbox_rret_call(1, MAIL_INBOX_TOOL_GET, inbox_rret_args)) return false;
    return inbox_bench_last_call_reply(&inbox_rret_bench, out_fixed, inbox_rret_reply, sizeof inbox_rret_reply);
}

static bool inbox_rret_last_thread(uint8_t out_thread_id[MAIL_ID_BYTES]) {
    const mail_messages_book *mail = inbox_bench_mail(&inbox_rret_bench);
    for (uint32_t index = 0; index < MAIL_THREADS_CAP; index++) {
        if (mail->threads[index].used == 0U) continue;
        memcpy(out_thread_id, mail->threads[index].thread_id, MAIL_ID_BYTES);
        return true;
    }
    return false;
}

static bool inbox_rret_seed_model_dm(uint8_t thread_id[MAIL_ID_BYTES], uint8_t reply_id[MAIL_ID_BYTES]) {
    if (!inbox_rret_open()) return false;
    if (!inbox_rret_deliver_dm("mid-rret-1", "snd-rret-1", "SECRET_RRET_BODY_ONE")) return false;
    if (!inbox_rret_last_thread(thread_id)) return false;
    if (!inbox_rret_draft_args(thread_id, 0x11, 0x31, reply_id)) return false;
    return inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_DRAFT_MODEL, inbox_rret_args);
}

static bool inbox_rret_try_approve_swept(const uint8_t reply_id[MAIL_ID_BYTES], call_reply *out_fixed) {
    inbox_rret_approve_args(reply_id, 0x31, 1);
    if (!inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_APPROVE, inbox_rret_args)) return false;
    return inbox_bench_last_call_reply(&inbox_rret_bench, out_fixed, inbox_rret_reply, sizeof inbox_rret_reply);
}

static bool inbox_rret_live_draft_ok(const uint8_t thread_id[MAIL_ID_BYTES],
                                     const uint8_t blob_hash[MAIL_HASH_BYTES]) {
    call_reply fixed;
    if (!inbox_bench_tick(&inbox_rret_bench, 7U * INBOX_RRET_DAY - 1U)) return false;
    if (!inbox_rret_get_text(thread_id, &fixed)) return false;
    if (strstr(inbox_rret_reply, "disclosure=1 | disclosure_version=1") == NULL) return false;
    if (strstr(inbox_rret_reply, "fate=present | blob=3131") == NULL) return false;
    return inbox_blob_fate(&inbox_system, blob_hash) == 1U;
}

static void t_inbox_rret_draft_sweeps_get_fate_and_refuses_approve(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t blob_hash[MAIL_HASH_BYTES];
    call_reply fixed;
    memset(blob_hash, 0x31, sizeof blob_hash);
    CHECK(test, inbox_rret_seed_model_dm(thread_id, reply_id));
    CHECK(test, inbox_rret_live_draft_ok(thread_id, blob_hash));
    CHECK(test, inbox_bench_tick(&inbox_rret_bench, 1U));
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, blob_hash), 2);
    CHECK(test, inbox_rret_get_text(thread_id, &fixed));
    CHECK(test, strstr(inbox_rret_reply, "fate=removed | blob=none\n") != NULL);
    CHECK(test, inbox_rret_try_approve_swept(reply_id, &fixed));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, inbox_rret_reply,
                 "The reply draft text has been swept by retention and cannot be approved.\n");
    CHECK(test, inbox_bench_log_lacks(&inbox_rret_bench, "SECRET_RRET_BODY_ONE"));
}

static bool inbox_rret_thread_with_msg(const char *needle, uint8_t out_thread_id[MAIL_ID_BYTES]) {
    const mail_messages_book *mail = inbox_bench_mail(&inbox_rret_bench);
    uint8_t want_hash[MAIL_HASH_BYTES];
    if (!sha256_of(needle, strlen(needle), want_hash)) return false;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        if (mail->messages[index].state == MAIL_STATE_EMPTY) continue;
        if (memcmp(mail->messages[index].text_hash, want_hash, MAIL_HASH_BYTES) != 0) continue;
        memcpy(out_thread_id, mail->messages[index].thread_id, MAIL_ID_BYTES);
        return true;
    }
    return false;
}

static bool inbox_rret_prepare_short_threads(uint8_t thread_one[MAIL_ID_BYTES],
                                             uint8_t thread_two[MAIL_ID_BYTES]) {
    if (!inbox_rret_open()) return false;
    if (!inbox_rret_deliver_dm("mid-rret-2a", "snd-rret-2a", "short draft body")) return false;
    if (!inbox_rret_deliver_dm("mid-rret-2b", "snd-rret-2b", "short approved body")) return false;
    if (!inbox_rret_thread_with_msg("short draft body", thread_one)) return false;
    if (!inbox_rret_thread_with_msg("short approved body", thread_two)) return false;
    return inbox_rret_call(1, MAIL_INBOX_TOOL_RETENTION_SET,
                           "{\"channel\":3,\"open_days\":10,\"closed_days\":2}");
}

static bool inbox_rret_seed_short_pair(uint8_t draft_id[MAIL_ID_BYTES], uint8_t approved_id[MAIL_ID_BYTES]) {
    uint8_t thread_one[MAIL_ID_BYTES];
    uint8_t thread_two[MAIL_ID_BYTES];
    if (!inbox_rret_prepare_short_threads(thread_one, thread_two)) return false;
    if (!inbox_rret_draft_args(thread_one, 0x21, 0x41, draft_id)) return false;
    if (!inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_DRAFT, inbox_rret_args)) return false;
    if (!inbox_rret_draft_args(thread_two, 0x22, 0x42, approved_id)) return false;
    if (!inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_DRAFT, inbox_rret_args)) return false;
    inbox_rret_approve_args(approved_id, 0x42, 1);
    return inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_APPROVE, inbox_rret_args);
}

static void t_inbox_rret_approved_and_shortened_retention_sweeps(ctest_t *test) {
    uint8_t draft_id[MAIL_ID_BYTES];
    uint8_t approved_id[MAIL_ID_BYTES];
    uint8_t draft_hash[MAIL_HASH_BYTES];
    uint8_t approved_hash[MAIL_HASH_BYTES];
    memset(draft_hash, 0x41, sizeof draft_hash);
    memset(approved_hash, 0x42, sizeof approved_hash);
    CHECK(test, inbox_rret_seed_short_pair(draft_id, approved_id));
    CHECK(test, inbox_bench_tick(&inbox_rret_bench, 2U * INBOX_RRET_DAY - 1U));
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, draft_hash), 1);
    CHECK(test, inbox_bench_tick(&inbox_rret_bench, 1U));
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, draft_hash), 2);
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, approved_hash), 1);
    CHECK(test, inbox_bench_tick(&inbox_rret_bench, 8U * INBOX_RRET_DAY - 1U));
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, approved_hash), 1);
    CHECK(test, inbox_bench_tick(&inbox_rret_bench, 1U));
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, approved_hash), 2);
}

static bool inbox_rret_seed_and_approve_pair(uint8_t thread_id[MAIL_ID_BYTES]) {
    uint8_t first_id[MAIL_ID_BYTES];
    uint8_t second_id[MAIL_ID_BYTES];
    if (!inbox_rret_open()) return false;
    if (!inbox_rret_deliver_dm("mid-rret-5", "snd-rret-5", "hello supersede")) return false;
    if (!inbox_rret_last_thread(thread_id)) return false;
    if (!inbox_rret_draft_args(thread_id, 0x61, 0x61, first_id)) return false;
    if (!inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_DRAFT, inbox_rret_args)) return false;
    if (!inbox_rret_draft_args(thread_id, 0x62, 0x62, second_id)) return false;
    if (!inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_DRAFT, inbox_rret_args)) return false;
    inbox_rret_approve_args(first_id, 0x61, 1);
    return inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_APPROVE, inbox_rret_args);
}

static void t_inbox_rret_superseded_draft_swept_on_approve(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t first_hash[MAIL_HASH_BYTES];
    uint8_t second_hash[MAIL_HASH_BYTES];
    call_reply fixed;
    memset(first_hash, 0x61, sizeof first_hash);
    memset(second_hash, 0x62, sizeof second_hash);
    CHECK(test, inbox_rret_seed_and_approve_pair(thread_id));
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, first_hash), 1);
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, second_hash), 2);
    CHECK(test, inbox_rret_get_text(thread_id, &fixed));
    CHECK(test, strstr(inbox_rret_reply, "fate=removed | blob=none\n") != NULL);
    CHECK(test, strstr(inbox_rret_reply, "fate=present | blob=6161") != NULL);
}

static bool inbox_rret_rewrite_model_twice(uint8_t thread_id[MAIL_ID_BYTES],
                                           uint8_t model_id[MAIL_ID_BYTES]) {
    if (!inbox_rret_open()) return false;
    if (!inbox_rret_deliver_dm("mid-rret-3", "snd-rret-3", "hello rewrite")) return false;
    if (!inbox_rret_last_thread(thread_id)) return false;
    if (!inbox_rret_draft_args(thread_id, 0x31, 0x51, model_id)) return false;
    if (!inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_DRAFT_MODEL, inbox_rret_args)) return false;
    inbox_rret_rewrite_args(model_id, 0x52);
    if (!inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_REWRITE, inbox_rret_args)) return false;
    inbox_rret_rewrite_args(model_id, 0x53);
    return inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_REWRITE, inbox_rret_args);
}

static bool inbox_rret_withdraw_and_redraft(const uint8_t thread_id[MAIL_ID_BYTES],
                                            const uint8_t model_id[MAIL_ID_BYTES]) {
    uint8_t fresh_id[MAIL_ID_BYTES];
    inbox_rret_id_args("reply_id", model_id);
    if (!inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_WITHDRAW, inbox_rret_args)) return false;
    if (!inbox_rret_draft_args(thread_id, 0x32, 0x54, fresh_id)) return false;
    return inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_DRAFT, inbox_rret_args);
}

static void t_inbox_rret_disclosure_survives_rewrites_through_tool(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t model_id[MAIL_ID_BYTES];
    call_reply fixed;
    mail_reply_ready ready;
    CHECK(test, inbox_rret_rewrite_model_twice(thread_id, model_id));
    CHECK(test, inbox_rret_get_text(thread_id, &fixed));
    CHECK(test, strstr(inbox_rret_reply, "disclosure=1 | disclosure_version=1") != NULL);
    inbox_rret_approve_args(model_id, 0x53, 3);
    CHECK(test, inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_APPROVE, inbox_rret_args));
    CHECK(test, inbox_bench_last_reply_ready(&inbox_rret_bench, &ready));
    CHECK_EQ_U64(test, ready.disclosure, 1);
    CHECK(test, inbox_rret_withdraw_and_redraft(thread_id, model_id));
    CHECK(test, inbox_rret_get_text(thread_id, &fixed));
    CHECK(test, strstr(inbox_rret_reply, "disclosure=0 | disclosure_version=0") != NULL);
}

static void t_inbox_rret_old_log_restarts_and_sweeps_bounded(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_rret_open() && inbox_rret_deliver_dm("mid-rret-4", "snd-rret-4", "hello old log"));
    CHECK(test, inbox_rret_last_thread(thread_id));
    for (uint8_t index = 1; index <= 40; index++) {
        uint8_t reply_id[MAIL_ID_BYTES];
        CHECK(test, inbox_rret_draft_args(thread_id, index, (uint8_t)(0x70U + index), reply_id));
        CHECK(test, inbox_rret_call(1, MAIL_INBOX_TOOL_REPLY_DRAFT, inbox_rret_args));
    }
    CHECK(test, inbox_bench_restart(&inbox_rret_bench));
    before = inbox_bench_count_log_kind(&inbox_rret_bench, MAIL_MESSAGE_REMOVED);
    CHECK(test, inbox_bench_tick(&inbox_rret_bench, 7U * INBOX_RRET_DAY));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&inbox_rret_bench, MAIL_MESSAGE_REMOVED) - before, 32);
    CHECK(test, inbox_bench_tick(&inbox_rret_bench, 0U));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&inbox_rret_bench, MAIL_MESSAGE_REMOVED) - before, 40);
}

CTEST_SUITE("inbox_replies_retention",
            {"draft_sweeps_get_fate_and_refuses_approve",
             t_inbox_rret_draft_sweeps_get_fate_and_refuses_approve},
            {"approved_and_shortened_retention_sweeps",
             t_inbox_rret_approved_and_shortened_retention_sweeps},
            {"superseded_draft_swept_on_approve", t_inbox_rret_superseded_draft_swept_on_approve},
            {"disclosure_survives_rewrites_through_tool",
             t_inbox_rret_disclosure_survives_rewrites_through_tool},
            {"old_log_restarts_and_sweeps_bounded",
             t_inbox_rret_old_log_restarts_and_sweeps_bounded})
