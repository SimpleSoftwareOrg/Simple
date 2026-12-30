#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench sys_setup_bench;
static evwire_report sys_setup_report;
static char sys_setup_args[256];
static char sys_setup_reply[1024];
static char sys_setup_body[512];

static bool inbox_setup_sys_mail(uint8_t caller, uint32_t person, uint16_t tool, const char *args) {
    inbox_bench_mail_req req = {.caller = caller, .person = person, .tool = tool, .args_json = args};
    return inbox_bench_mail_call(&sys_setup_bench, &req);
}

static bool inbox_setup_sys_src(uint8_t caller, uint32_t person, uint16_t tool, const char *args) {
    inbox_bench_mail_req req = {.caller = caller, .person = person, .tool = tool, .args_json = args};
    return inbox_bench_sources_call(&sys_setup_bench, &req);
}

static bool inbox_setup_sys_open(void) {
    static const inbox_bench_hook_account accts[] = {{.product = 1, .account_id = "acct_sys_setup"}};
    static const inbox_bench_hook_cfg cfg = {
        .dm_window_s = 3600, .comment_window_s = 86400, .accounts = accts, .count = 1};
    if (!inbox_bench_open(&sys_setup_bench, EVWIRE_STRICT, &sys_setup_report)) return false;
    if (!inbox_bench_start(&sys_setup_bench)) return false;
    if (!inbox_bench_set_hook_settings(&sys_setup_bench, &cfg)) return false;
    if (!inbox_bench_seed_owner(&sys_setup_bench, "owner-set@example.invalid")) return false;
    if (!inbox_bench_add_person(&sys_setup_bench, 1, "Owner Set", "owner-set@example.invalid")) return false;
    if (!inbox_bench_add_person(&sys_setup_bench, 2, "Staff Set", "staff-set@example.invalid")) return false;
    return inbox_bench_enable_sources(&sys_setup_bench);
}

static int64_t inbox_setup_sys_now_s(void) {
    ports_wall_time_t now = {0};
    (void)simclock_wall_now(&sys_setup_bench.clock, &now);
    return now.sec;
}

static bool inbox_setup_sys_deliver_dm(const char *mid, const char *sender, const char *text) {
    inbox_bench_hook_spec spec = {.body = sys_setup_body, .product = 1, .store_blob = 1};
    int64_t now_s = inbox_setup_sys_now_s();
    snprintf(sys_setup_body, sizeof sys_setup_body,
             "{\"object\":\"page\",\"entry\":[{\"id\":\"acct_sys_setup\",\"time\":%lld,"
             "\"messaging\":[{\"sender\":{\"id\":\"%s\"},\"recipient\":{\"id\":\"acct_sys_setup\"},"
             "\"timestamp\":%lld,\"message\":{\"mid\":\"%s\",\"text\":\"%s\"}}]}]}",
             (long long)now_s, sender, (long long)now_s * 1000LL, mid, text);
    return inbox_bench_deliver_hook(&sys_setup_bench, &spec);
}

static void inbox_setup_sys_draft_json(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t tag, char *out_buf) {
    char th_hex[33];
    char nonce_hex[33];
    char hash_hex[65];
    uint8_t nonce[MAIL_ID_BYTES];
    uint8_t hash[MAIL_HASH_BYTES];
    memset(nonce, tag, sizeof nonce);
    memset(hash, (uint8_t)(tag + 1U), sizeof hash);
    inbox_bench_hex(thread_id, MAIL_ID_BYTES, th_hex);
    inbox_bench_hex(nonce, MAIL_ID_BYTES, nonce_hex);
    inbox_bench_hex(hash, MAIL_HASH_BYTES, hash_hex);
    snprintf(out_buf, 256,
             "{\"thread_id\":\"%s\",\"nonce\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":16}}",
             th_hex, nonce_hex, hash_hex);
}

static void inbox_setup_sys_expect_mail(ctest_t *test, uint32_t person, uint16_t tool, const char *args) {
    call_reply fixed;
    CHECK(test, inbox_setup_sys_mail(1, person, tool, args));
    CHECK(test, inbox_bench_last_call_reply(&sys_setup_bench, &fixed, sys_setup_reply, sizeof sys_setup_reply));
}

static void inbox_setup_sys_expect_str(ctest_t *test, uint32_t person, uint16_t tool, const char *args) {
    inbox_setup_sys_expect_mail(test, person, tool, args);
    CHECK_EQ_STR(test, sys_setup_reply, "Not found: no such thread.\n");
}

static void t_sys_grant_revoke_and_expiry(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    call_reply fixed;
    CHECK(test, inbox_setup_sys_open());
    CHECK(test, inbox_setup_sys_deliver_dm("mid_set_1", "guest_set_1", "secret_guest_line_one"));
    memcpy(thread_id, inbox_bench_mail(&sys_setup_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    inbox_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(sys_setup_args, sizeof sys_setup_args, "{\"thread_id\":\"%s\"}", hex);
    inbox_setup_sys_expect_str(test, 2, 1, sys_setup_args);
    snprintf(sys_setup_args, sizeof sys_setup_args, "{\"person\":2,\"thread_id\":\"%s\",\"end_utc\":%lld}",
             hex, (long long)(inbox_setup_sys_now_s() + 10));
    inbox_setup_sys_expect_mail(test, 1, 12, sys_setup_args);
    snprintf(sys_setup_args, sizeof sys_setup_args, "{\"thread_id\":\"%s\"}", hex);
    CHECK(test, inbox_setup_sys_mail(1, 2, 1, sys_setup_args));
    CHECK(test, inbox_bench_last_call_reply(&sys_setup_bench, &fixed, sys_setup_reply, sizeof sys_setup_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    inbox_setup_sys_draft_json(thread_id, 0x31, sys_setup_args);
    CHECK(test, inbox_setup_sys_mail(1, 2, 4, sys_setup_args));
    CHECK(test, inbox_bench_last_call_reply(&sys_setup_bench, &fixed, sys_setup_reply, sizeof sys_setup_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK(test, inbox_bench_tick(&sys_setup_bench, 11));
    snprintf(sys_setup_args, sizeof sys_setup_args, "{\"thread_id\":\"%s\"}", hex);
    inbox_setup_sys_expect_str(test, 2, 1, sys_setup_args);
}

static void t_sys_revoke_stops_granted_responder(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    call_reply fixed;
    CHECK(test, inbox_setup_sys_open());
    CHECK(test, inbox_setup_sys_deliver_dm("mid_set_2", "guest_set_2", "hello_revoke_text"));
    memcpy(thread_id, inbox_bench_mail(&sys_setup_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    inbox_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(sys_setup_args, sizeof sys_setup_args, "{\"person\":2,\"thread_id\":\"%s\"}", hex);
    CHECK(test, inbox_setup_sys_mail(1, 1, 12, sys_setup_args));
    CHECK(test, inbox_setup_sys_mail(1, 1, 13, sys_setup_args));
    CHECK(test, inbox_bench_last_call_reply(&sys_setup_bench, &fixed, sys_setup_reply, sizeof sys_setup_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    snprintf(sys_setup_args, sizeof sys_setup_args, "{\"thread_id\":\"%s\"}", hex);
    CHECK(test, inbox_setup_sys_mail(1, 2, 1, sys_setup_args));
    CHECK(test, inbox_bench_last_call_reply(&sys_setup_bench, &fixed, sys_setup_reply, sizeof sys_setup_reply));
    CHECK_EQ_STR(test, sys_setup_reply, "Not found: no such thread.\n");
}

static void t_sys_window_set_moves_waiting_deadline(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    const mail_reply_thread_slot *thread;
    int64_t closes_utc = 0;
    call_reply fixed;
    CHECK(test, inbox_setup_sys_open());
    CHECK(test, inbox_setup_sys_mail(1, 1, 14, "{\"channel\":3,\"window_s\":120}"));
    CHECK(test, inbox_bench_last_call_reply(&sys_setup_bench, &fixed, sys_setup_reply, sizeof sys_setup_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK(test, inbox_setup_sys_deliver_dm("mid_win_1", "guest_win_1", "hello_window_text"));
    memcpy(thread_id, inbox_bench_mail(&sys_setup_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    thread = mail_replies_find_thread(inbox_bench_replies(&sys_setup_bench), thread_id);
    CHECK(test, thread != NULL);
    CHECK(test, mail_replies_window_closes_utc(inbox_bench_replies(&sys_setup_bench), thread, &closes_utc));
    CHECK_EQ_I64(test, closes_utc, thread->last_inbound_utc + 120);
}

static void t_sys_source_disabled_stops_taking_messages(ctest_t *test) {
    uint32_t before_msgs;
    uint32_t before_polls;
    call_reply fixed;
    CHECK(test, inbox_setup_sys_open());
    CHECK(test, inbox_setup_sys_src(1, 1, 3, "{\"source\":\"hooks\",\"enabled\":false}"));
    CHECK(test, inbox_bench_last_sources_reply(&sys_setup_bench, &fixed, sys_setup_reply, sizeof sys_setup_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    before_msgs = inbox_bench_mail(&sys_setup_bench)->message_count;
    CHECK(test, inbox_setup_sys_deliver_dm("mid_off_1", "guest_off_1", "should_not_enter"));
    CHECK_EQ_U64(test, inbox_bench_mail(&sys_setup_bench)->message_count, before_msgs);
    CHECK(test, inbox_setup_sys_src(1, 1, 3, "{\"source\":\"telegram\",\"enabled\":false}"));
    CHECK(test, inbox_setup_sys_src(1, 1, 3, "{\"source\":\"reviews\",\"enabled\":false}"));
    before_polls = inbox_bench_count_log_kind(&sys_setup_bench, SOURCES_POLL_STARTED);
    CHECK(test, inbox_bench_tick(&sys_setup_bench, 120));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&sys_setup_bench, SOURCES_POLL_STARTED), before_polls);
}

static void t_sys_erase_thread_sweeps_and_hides_for_everyone(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t blob_hash[MAIL_HASH_BYTES];
    uint32_t before_rem;
    char hex[33];
    CHECK(test, inbox_setup_sys_open());
    CHECK(test, inbox_setup_sys_deliver_dm("mid_erase_1", "guest_erase_1", "private_erase_marker"));
    memcpy(thread_id, inbox_bench_mail(&sys_setup_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    memcpy(blob_hash, inbox_bench_mail(&sys_setup_bench)->messages[0].text_hash, MAIL_HASH_BYTES);
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, blob_hash), 1);
    inbox_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    before_rem = inbox_bench_count_log_kind(&sys_setup_bench, MAIL_MESSAGE_REMOVED);
    snprintf(sys_setup_args, sizeof sys_setup_args, "{\"thread_id\":\"%s\",\"confirm\":\"erase thread %s\"}", hex, hex);
    inbox_setup_sys_expect_mail(test, 1, 16, sys_setup_args);
    CHECK_EQ_STR(test, sys_setup_reply, "{\"erased\":true,\"swept\":1,\"remaining\":0}\n");
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&sys_setup_bench, MAIL_MESSAGE_REMOVED), before_rem + 1U);
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, blob_hash), 2);
    snprintf(sys_setup_args, sizeof sys_setup_args, "{\"thread_id\":\"%s\"}", hex);
    inbox_setup_sys_expect_str(test, 1, 1, sys_setup_args);
    inbox_setup_sys_expect_str(test, 2, 1, sys_setup_args);
    CHECK(test, inbox_bench_audit_lacks(&sys_setup_bench, "private_erase_marker"));
    CHECK(test, inbox_bench_audit_lacks(&sys_setup_bench, "guest_erase_1"));
}

static void t_sys_non_owner_refused_on_all_setup_actions(ctest_t *test) {
    call_reply fixed;
    CHECK(test, inbox_setup_sys_open());
    for (uint16_t tool = 11; tool <= 16; tool++) {
        CHECK(test, inbox_setup_sys_mail(1, 2, tool, "{}"));
        CHECK(test, inbox_bench_last_call_reply(&sys_setup_bench, &fixed, sys_setup_reply, sizeof sys_setup_reply));
        CHECK_EQ_U64(test, fixed.is_error, 1);
        CHECK_EQ_STR(test, sys_setup_reply, "Refused: owner access is required.\n");
    }
    for (uint16_t tool = 2; tool <= 5; tool++) {
        CHECK(test, inbox_setup_sys_src(1, 2, tool, "{}"));
        CHECK(test, inbox_bench_last_sources_reply(&sys_setup_bench, &fixed, sys_setup_reply, sizeof sys_setup_reply));
        CHECK_EQ_U64(test, fixed.is_error, 1);
        CHECK_EQ_STR(test, sys_setup_reply, "Refused: owner access is required.\n");
    }
}

CTEST_SUITE("inbox_setup_system",
            {"sys_grant_revoke_and_expiry", t_sys_grant_revoke_and_expiry},
            {"sys_revoke_stops_granted_responder", t_sys_revoke_stops_granted_responder},
            {"sys_window_set_moves_waiting_deadline", t_sys_window_set_moves_waiting_deadline},
            {"sys_source_disabled_stops_taking_messages", t_sys_source_disabled_stops_taking_messages},
            {"sys_erase_thread_sweeps_and_hides_for_everyone", t_sys_erase_thread_sweeps_and_hides_for_everyone},
            {"sys_non_owner_refused_on_all_setup_actions", t_sys_non_owner_refused_on_all_setup_actions})
