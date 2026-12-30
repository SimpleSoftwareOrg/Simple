#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench win_bench;
static evwire_report win_report;

static bool inbox_win_open(ctest_t *test) {
    static const inbox_bench_hook_account hook_accounts[] = {
        {.product = 1, .account_id = "hook_win_acct_1"},
    };
    static const inbox_bench_hook_cfg hook_cfg = {
        .dm_window_s = 3600, .comment_window_s = 604800,
        .accounts = hook_accounts, .count = 1};
    if (!inbox_bench_open(&win_bench, EVWIRE_STRICT, &win_report)) return false;
    if (!inbox_bench_start(&win_bench)) return false;
    if (!inbox_bench_add_chat(&win_bench, 2001)) return false;
    if (!inbox_bench_set_tg_settings(&win_bench, 60, 0, 20)) return false;
    if (!inbox_bench_set_hook_settings(&win_bench, &hook_cfg)) return false;
    if (!inbox_bench_seed_owner(&win_bench, "owner-win@example.invalid")) return false;
    if (!inbox_bench_add_person(&win_bench, 1, "Owner Win", "owner-win@example.invalid")) return false;
    CHECK(test, win_bench.plan.built);
    return inbox_bench_enable_sources(&win_bench);
}

static size_t inbox_win_append_i64(char *out, int64_t value) {
    char digits[24];
    size_t dlen = 0;
    size_t pos = 0;
    int64_t rem = value;
    while (rem > 0 && dlen < sizeof digits) {
        digits[dlen] = (char)('0' + (rem % 10));
        rem /= 10;
        dlen += 1U;
    }
    while (dlen > 0) {
        dlen -= 1U;
        out[pos] = digits[dlen];
        pos += 1U;
    }
    return pos;
}

static bool inbox_win_deliver_dm(const char *mid, int64_t timestamp_ms) {
    static char body[512];
    static const char prefix[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"hook_win_acct_1\",\"time\":1769940000,"
        "\"messaging\":[{\"sender\":{\"id\":\"hook_win_guest\"},"
        "\"recipient\":{\"id\":\"hook_win_acct_1\"},\"timestamp\":";
    static const char mid_part[] = ",\"message\":{\"mid\":\"";
    static const char suffix[] = "\",\"text\":\"fake dm\"}}]}]}";
    size_t pos = 0;
    memcpy(body + pos, prefix, sizeof prefix - 1U);
    pos += sizeof prefix - 1U;
    pos += inbox_win_append_i64(body + pos, timestamp_ms);
    memcpy(body + pos, mid_part, sizeof mid_part - 1U);
    pos += sizeof mid_part - 1U;
    memcpy(body + pos, mid, strlen(mid));
    pos += strlen(mid);
    memcpy(body + pos, suffix, sizeof suffix);
    inbox_bench_hook_spec spec = {.body = body, .product = 1, .store_blob = 1};
    return inbox_bench_deliver_hook(&win_bench, &spec);
}

static bool inbox_win_draft(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t tag,
                            uint8_t out_reply_id[MAIL_ID_BYTES], mail_reply_draft *out_draft) {
    memset(out_draft, 0, sizeof *out_draft);
    memcpy(out_draft->thread_id, thread_id, MAIL_ID_BYTES);
    memset(out_draft->text_hash, 0x93, MAIL_HASH_BYTES);
    memset(out_draft->nonce, tag, MAIL_ID_BYTES);
    out_draft->text_bytes = 24;
    out_draft->author_kind = MAIL_AUTHOR_PERSON;
    out_draft->person = 5;
    if (!mail_replies_derive_id(thread_id, out_draft->nonce, out_reply_id)) return false;
    return inbox_bench_draft_reply(&win_bench, out_draft);
}

static bool inbox_win_approve(const uint8_t reply_id[MAIL_ID_BYTES], const mail_reply_draft *draft) {
    mail_reply_approve req;
    memset(&req, 0, sizeof req);
    memcpy(req.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(req.expected_hash, draft->text_hash, MAIL_HASH_BYTES);
    req.revision = 1;
    req.person = 5;
    return inbox_bench_approve_reply(&win_bench, &req);
}

static void t_webhook_dm_approved_one_second_before_close_with_channel_zero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t msg_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_draft draft;
    mail_reply_ready ready;
    int64_t closes = 0;
    CHECK(test, inbox_win_open(test));
    CHECK_EQ_U64(test, mail_replies_window_s(inbox_bench_replies(&win_bench), 3), 0);
    CHECK(test, inbox_win_deliver_dm("win_mid_1", (int64_t)INBOX_BENCH_START_UTC * 1000));
    memcpy(msg_id, inbox_bench_mail(&win_bench)->messages[0].message_id, MAIL_ID_BYTES);
    memcpy(thread_id, inbox_bench_mail(&win_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    CHECK(test, mail_messages_window_closes_utc(inbox_bench_mail(&win_bench), msg_id, &closes));
    CHECK_EQ_I64(test, closes, (int64_t)INBOX_BENCH_START_UTC + 3600);
    CHECK(test, inbox_win_draft(thread_id, 0x11, reply_id, &draft));
    CHECK(test, inbox_bench_tick(&win_bench, 3599));
    CHECK(test, inbox_win_approve(reply_id, &draft));
    CHECK(test, inbox_bench_last_reply_ready(&win_bench, &ready));
    CHECK_EQ_U64(test, ready.channel, 3);
}

static void t_webhook_dm_refused_one_second_after_close_with_channel_zero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_draft draft;
    mail_reply_rejected rejected;
    CHECK(test, inbox_win_open(test));
    CHECK_EQ_U64(test, mail_replies_window_s(inbox_bench_replies(&win_bench), 3), 0);
    CHECK(test, inbox_win_deliver_dm("win_mid_2", (int64_t)INBOX_BENCH_START_UTC * 1000));
    memcpy(thread_id, inbox_bench_mail(&win_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    CHECK(test, inbox_win_draft(thread_id, 0x22, reply_id, &draft));
    CHECK(test, inbox_bench_tick(&win_bench, 3601));
    CHECK(test, inbox_win_approve(reply_id, &draft));
    CHECK(test, inbox_bench_last_reply_reject(&win_bench, &rejected));
    CHECK_EQ_U64(test, rejected.reason, 17);
    CHECK_EQ_I64(test, rejected.detail_utc, (int64_t)INBOX_BENCH_START_UTC + 3600);
}

static void inbox_win_check_moved_edges(ctest_t *test, const uint8_t thread_id[MAIL_ID_BYTES],
                                        int64_t expected_close) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_draft draft;
    mail_reply_ready ready;
    mail_reply_rejected rejected;
    mail_reply_withdraw drop = {.person = 5};
    CHECK(test, inbox_win_draft(thread_id, 0x33, reply_id, &draft));
    CHECK(test, inbox_bench_tick(&win_bench, 3599));
    CHECK(test, inbox_win_approve(reply_id, &draft));
    CHECK(test, inbox_bench_last_reply_ready(&win_bench, &ready));
    memcpy(drop.reply_id, reply_id, MAIL_ID_BYTES);
    CHECK(test, inbox_bench_step(&win_bench, MAIL_REPLY_WITHDRAW, &drop, sizeof drop) == EVSTEP_DONE);
    CHECK(test, inbox_win_draft(thread_id, 0x34, reply_id, &draft));
    CHECK(test, inbox_bench_tick(&win_bench, 2));
    CHECK(test, inbox_win_approve(reply_id, &draft));
    CHECK(test, inbox_bench_last_reply_reject(&win_bench, &rejected));
    CHECK_EQ_U64(test, rejected.reason, 17);
    CHECK_EQ_I64(test, rejected.detail_utc, expected_close);
}

static void t_later_inbound_moves_limit_and_restart_keeps_it(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    int64_t closes = 0;
    CHECK(test, inbox_win_open(test));
    CHECK(test, inbox_win_deliver_dm("win_mid_3", (int64_t)INBOX_BENCH_START_UTC * 1000));
    memcpy(thread_id, inbox_bench_mail(&win_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    CHECK(test, inbox_bench_tick(&win_bench, 1800));
    CHECK(test, inbox_win_deliver_dm("win_mid_4", ((int64_t)INBOX_BENCH_START_UTC + 1800) * 1000));
    CHECK(test, inbox_bench_restart(&win_bench));
    CHECK(test, mail_replies_window_closes_utc(inbox_bench_replies(&win_bench),
                                               mail_replies_find_thread(inbox_bench_replies(&win_bench), thread_id),
                                               &closes));
    CHECK_EQ_I64(test, closes, (int64_t)INBOX_BENCH_START_UTC + 5400);
    inbox_win_check_moved_edges(test, thread_id, (int64_t)INBOX_BENCH_START_UTC + 5400);
}

static bool inbox_win_answer_tg(const char *body) {
    const inbox_bench_req *req = NULL;
    for (uint32_t idx = win_bench.request_count; idx > 0; idx--) {
        if (inbox_bench_req_host_is(&win_bench.requests[idx - 1U], "api.telegram.org")) {
            req = &win_bench.requests[idx - 1U];
            break;
        }
    }
    if (req == NULL) return false;
    inbox_bench_answer_spec spec = {.go_seq = req->fixed.go_seq, .body = body, .status = 200,
                                    .driver_outcome = TELEGRAM_IN_DRIVER_ANSWERED, .in_blob = 1,
                                    .exchanged = 1};
    return inbox_bench_answer(&win_bench, &spec);
}

static void t_telegram_thread_without_close_time_is_unaffected(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":101,\"message\":{\"message_id\":102,\"date\":1769940001,"
        "\"chat\":{\"id\":2001,\"type\":\"private\"},\"from\":{\"id\":2001},\"text\":\"no window\"}}]}";
    uint8_t msg_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_draft draft;
    mail_reply_ready ready;
    int64_t closes = 42;
    CHECK(test, inbox_win_open(test));
    CHECK(test, inbox_bench_tick(&win_bench, 0));
    CHECK(test, inbox_bench_tick(&win_bench, 1));
    CHECK(test, inbox_win_answer_tg(body));
    memcpy(msg_id, inbox_bench_mail(&win_bench)->messages[0].message_id, MAIL_ID_BYTES);
    memcpy(thread_id, inbox_bench_mail(&win_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    CHECK(test, !mail_messages_window_closes_utc(inbox_bench_mail(&win_bench), msg_id, &closes));
    CHECK_EQ_I64(test, closes, 0);
    CHECK(test, inbox_bench_tick(&win_bench, 20U * 86400U));
    CHECK(test, inbox_win_draft(thread_id, 0x44, reply_id, &draft));
    CHECK(test, inbox_win_approve(reply_id, &draft));
    CHECK(test, inbox_bench_last_reply_ready(&win_bench, &ready));
    CHECK_EQ_U64(test, ready.channel, 1);
}

static void inbox_win_fold_one(uint16_t kind, const void *payload, uint32_t length) {
    ev_head head = {.len = length, .kind = kind, .time_us = (int64_t)INBOX_BENCH_START_UTC * 1000000};
    evstep_fold(&win_bench.plan, 0, &head, payload);
}

static void inbox_win_seed_old_log(mail_thread_opened *opened, mail_message_received *recv) {
    memset(opened, 0, sizeof *opened);
    memset(opened->thread_id, 0x71, MAIL_ID_BYTES);
    opened->opened_utc = INBOX_BENCH_START_UTC;
    opened->channel = 3;
    memset(recv, 0, sizeof *recv);
    memset(recv->message_id, 0x51, MAIL_ID_BYTES);
    memcpy(recv->thread_id, opened->thread_id, MAIL_ID_BYTES);
    memset(recv->text_hash, 0x31, MAIL_HASH_BYTES);
    memset(recv->sender_hash, 0x41, MAIL_HASH_BYTES);
    recv->received_utc = INBOX_BENCH_START_UTC;
    recv->text_bytes = 12;
    recv->channel = 3;
    inbox_win_fold_one(MAIL_THREAD_OPENED, opened, sizeof *opened);
    inbox_win_fold_one(MAIL_MESSAGE_RECEIVED, recv, sizeof *recv);
}

static void t_old_log_without_new_entries_folds_same_state(ctest_t *test) {
    mail_thread_opened opened;
    mail_message_received recv;
    mail_message_removed removed;
    int64_t closes = 1;
    CHECK(test, inbox_bench_open(&win_bench, EVWIRE_STRICT, &win_report));
    inbox_win_seed_old_log(&opened, &recv);
    CHECK(test, mail_messages_find(inbox_bench_mail(&win_bench), recv.message_id) != NULL);
    CHECK(test, !mail_messages_window_closes_utc(inbox_bench_mail(&win_bench), recv.message_id, &closes));
    CHECK_EQ_I64(test, closes, 0);
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, recv.text_hash), 1);
    CHECK(test, !mail_replies_window_closes_utc(inbox_bench_replies(&win_bench),
                                                mail_replies_find_thread(inbox_bench_replies(&win_bench),
                                                                         opened.thread_id),
                                                &closes));
    memset(&removed, 0, sizeof removed);
    memcpy(removed.message_id, recv.message_id, MAIL_ID_BYTES);
    memcpy(removed.blob_hash, recv.text_hash, MAIL_HASH_BYTES);
    removed.removed_utc = INBOX_BENCH_START_UTC + 86400;
    removed.channel = 3;
    removed.reason = 1;
    inbox_win_fold_one(MAIL_MESSAGE_REMOVED, &removed, sizeof removed);
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, recv.text_hash), 2);
}

CTEST_SUITE("inbox_window",
            {"webhook_dm_approved_one_second_before_close_with_channel_zero",
             t_webhook_dm_approved_one_second_before_close_with_channel_zero},
            {"webhook_dm_refused_one_second_after_close_with_channel_zero",
             t_webhook_dm_refused_one_second_after_close_with_channel_zero},
            {"later_inbound_moves_limit_and_restart_keeps_it",
             t_later_inbound_moves_limit_and_restart_keeps_it},
            {"telegram_thread_without_close_time_is_unaffected",
             t_telegram_thread_without_close_time_is_unaffected},
            {"old_log_without_new_entries_folds_same_state",
             t_old_log_without_new_entries_folds_same_state})
