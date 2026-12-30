#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench flow_bench;
static evwire_report flow_report;

static bool open_flow_bench(ctest_t *test) {
    static const inbox_bench_hook_account hook_accounts[] = {
        {.product = 1, .account_id = "hook_acct_page_sentinel"},
        {.product = 2, .account_id = "hook_acct_ig_sentinel"},
    };
    static const inbox_bench_hook_cfg hook_cfg = {
        .dm_window_s = 86400, .comment_window_s = 604800,
        .accounts = hook_accounts, .count = 2};
    if (!inbox_bench_open(&flow_bench, EVWIRE_STRICT, &flow_report)) return false;
    if (!inbox_bench_start(&flow_bench)) return false;
    if (!inbox_bench_add_chat(&flow_bench, 1001)) return false;
    if (!inbox_bench_set_tg_settings(&flow_bench, 60, 0, 20)) return false;
    if (!inbox_bench_set_reviews_settings(&flow_bench, 3600, 7)) return false;
    if (!inbox_bench_set_hook_settings(&flow_bench, &hook_cfg)) return false;
    if (!inbox_bench_seed_owner(&flow_bench, "owner-flow@example.invalid")) return false;
    if (!inbox_bench_add_person(&flow_bench, 1, "Owner Flow", "owner-flow@example.invalid")) return false;
    CHECK(test, flow_bench.plan.built);
    return inbox_bench_enable_sources(&flow_bench);
}

static bool deliver_hook_body(uint8_t product, const char *body) {
    inbox_bench_hook_spec spec = {.body = body, .product = product, .store_blob = 1};
    return inbox_bench_deliver_hook(&flow_bench, &spec);
}

static bool answer_tg_body(const char *body, uint16_t status, uint8_t in_blob) {
    const inbox_bench_req *req = inbox_bench_find_host(&flow_bench, "api.telegram.org",
                                                       flow_bench.request_count > 0 ? 0 : 99);
    for (uint32_t idx = flow_bench.request_count; idx > 0; idx--) {
        if (inbox_bench_req_host_is(&flow_bench.requests[idx - 1U], "api.telegram.org")) {
            req = &flow_bench.requests[idx - 1U];
            break;
        }
    }
    if (req == NULL) return false;
    inbox_bench_answer_spec spec = {.go_seq = req->fixed.go_seq, .body = body, .status = status,
                                    .driver_outcome = TELEGRAM_IN_DRIVER_ANSWERED, .in_blob = in_blob,
                                    .exchanged = 1};
    return inbox_bench_answer(&flow_bench, &spec);
}

static bool answer_rev_body(const char *body, uint16_t status, uint8_t in_blob) {
    const inbox_bench_req *req = NULL;
    for (uint32_t idx = flow_bench.request_count; idx > 0; idx--) {
        if (inbox_bench_req_host_is(&flow_bench.requests[idx - 1U], "mybusiness.googleapis.com")) {
            req = &flow_bench.requests[idx - 1U];
            break;
        }
    }
    if (req == NULL) return false;
    inbox_bench_answer_spec spec = {.go_seq = req->fixed.go_seq, .body = body, .status = status,
                                    .driver_outcome = REVIEWS_IN_DRIVER_ANSWERED, .in_blob = in_blob,
                                    .exchanged = 1};
    return inbox_bench_answer(&flow_bench, &spec);
}

static void t_telegram_poll_two_allowed_one_dropped_offset_once(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":10,\"message\":{\"message_id\":1,\"date\":1769940001,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"alpha fake one\"}},"
        "{\"update_id\":11,\"message\":{\"message_id\":2,\"date\":1769940002,"
        "\"chat\":{\"id\":9999,\"type\":\"private\"},\"from\":{\"id\":9999},\"text\":\"blocked fake two\"}},"
        "{\"update_id\":12,\"message\":{\"message_id\":3,\"date\":1769940003,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"gamma fake three\"}}]}";
    mail_waiting_counts waiting;
    telegram_in_counts counts;
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_tg_body(body, 200, 1));
    waiting = mail_messages_waiting(inbox_bench_mail(&flow_bench), SOURCES_CHANNEL_TELEGRAM);
    counts = telegram_in_last_counts(inbox_bench_telegram(&flow_bench));
    CHECK_EQ_U64(test, waiting.new_count, 2);
    CHECK_EQ_U64(test, waiting.seen_count, 0);
    CHECK_EQ_U64(test, waiting.total, 2);
    CHECK_EQ_U64(test, counts.updates, 3);
    CHECK_EQ_U64(test, counts.accepted, 2);
    CHECK_EQ_U64(test, counts.dropped, 1);
    CHECK_EQ_I64(test, telegram_in_offset(inbox_bench_telegram(&flow_bench)), 13);
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&flow_bench, SOURCES_OFFSET_ADVANCED), 1);
    CHECK_EQ_U64(test, inbox_bench_outcall_blobs(&flow_bench)->by_outcome[0], 1);
}

static void t_review_and_edit_share_one_thread_with_two_records(ctest_t *test) {
    static const char first_body[] =
        "{\"reviews\":[{\"reviewId\":\"rv-fake-1\",\"reviewer\":{\"displayName\":\"Fake Person One\"},"
        "\"name\":\"accounts/101/locations/202/reviews/rv-fake-1\",\"starRating\":\"THREE\","
        "\"comment\":\"first fake review\",\"createTime\":\"2026-01-31T10:00:00Z\","
        "\"updateTime\":\"2026-01-31T12:00:00Z\"}]}";
    static const char edit_body[] =
        "{\"reviews\":[{\"reviewId\":\"rv-fake-1\",\"reviewer\":{\"displayName\":\"Fake Person One\"},"
        "\"name\":\"accounts/101/locations/202/reviews/rv-fake-1\",\"starRating\":\"FIVE\","
        "\"comment\":\"edited fake review\",\"createTime\":\"2026-01-31T10:00:00Z\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    uint8_t thread_key[SOURCES_HASH_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    const mail_message_slot *slots[4];
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_rev_body(first_body, 200, 1));
    CHECK(test, inbox_bench_tick(&flow_bench, 3600));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_rev_body(edit_body, 200, 1));
    CHECK(test, reviews_in_thread_hash(core_str_from_cstr("rv-fake-1"), thread_key));
    CHECK(test, mail_messages_derive_thread_id(SOURCES_CHANNEL_REVIEWS, thread_key, thread_id));
    CHECK_EQ_U64(test, mail_messages_thread(inbox_bench_mail(&flow_bench), thread_id, slots, 4), 2);
    CHECK_EQ_U64(test, inbox_bench_mail(&flow_bench)->thread_count, 1);
    CHECK_EQ_U64(test, inbox_bench_mail(&flow_bench)->message_count, 2);
}

static void t_person_marks_seen_and_answered_update_waiting(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":20,\"message\":{\"message_id\":21,\"date\":1769940010,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"question one\"}},"
        "{\"update_id\":21,\"message\":{\"message_id\":22,\"date\":1769940011,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"question two\"}}]}";
    uint8_t id_one[MAIL_ID_BYTES];
    mail_waiting_counts waiting;
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_tg_body(body, 200, 1));
    memcpy(id_one, inbox_bench_mail(&flow_bench)->messages[0].message_id, MAIL_ID_BYTES);
    CHECK(test, inbox_bench_mark(&flow_bench, MAIL_MARK_SEEN, id_one, 7));
    waiting = mail_messages_waiting(inbox_bench_mail(&flow_bench), SOURCES_CHANNEL_TELEGRAM);
    CHECK_EQ_U64(test, waiting.new_count, 1);
    CHECK_EQ_U64(test, waiting.seen_count, 1);
    CHECK_EQ_U64(test, waiting.total, 2);
    CHECK(test, inbox_bench_mark(&flow_bench, MAIL_MARK_ANSWERED, id_one, 7));
    waiting = mail_messages_waiting(inbox_bench_mail(&flow_bench), SOURCES_CHANNEL_TELEGRAM);
    CHECK_EQ_U64(test, waiting.new_count, 1);
    CHECK_EQ_U64(test, waiting.seen_count, 0);
    CHECK_EQ_U64(test, waiting.total, 1);
}

static void flow_check_removed_fate(ctest_t *test, const uint8_t text_hash[MAIL_HASH_BYTES]) {
    CHECK_EQ_U64(test, mail_messages_blob_fate(inbox_bench_mail(&flow_bench), text_hash), 2);
    CHECK_EQ_U64(test, inbox_blob_fate(&inbox_system, text_hash), 2);
}

static void t_retention_sweep_removes_text_refs_and_keeps_records(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":30,\"message\":{\"message_id\":31,\"date\":1769940020,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"expire soon fake\"}}]}";
    uint8_t text_hash[MAIL_HASH_BYTES];
    uint8_t msg_id[MAIL_ID_BYTES];
    uint8_t zero_hash[MAIL_HASH_BYTES] = {0};
    const mail_message_slot *slot;
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_tg_body(body, 200, 1));
    if (inbox_bench_mail(&flow_bench)->message_count == 0) return;
    memcpy(msg_id, inbox_bench_mail(&flow_bench)->messages[0].message_id, MAIL_ID_BYTES);
    memcpy(text_hash, inbox_bench_mail(&flow_bench)->messages[0].text_hash, MAIL_HASH_BYTES);
    CHECK_EQ_U64(test, mail_messages_blob_fate(inbox_bench_mail(&flow_bench), text_hash), 1);
    CHECK(test, inbox_bench_tick(&flow_bench, 30U * 86400U - 1U));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&flow_bench, MAIL_MESSAGE_REMOVED), 0);
    CHECK(test, inbox_bench_tick(&flow_bench, 2U));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&flow_bench, MAIL_MESSAGE_REMOVED), 1);
    flow_check_removed_fate(test, text_hash);
    slot = mail_messages_find(inbox_bench_mail(&flow_bench), msg_id);
    CHECK(test, slot != NULL);
    CHECK_EQ_U64(test, slot->state, 5);
    CHECK_EQ_U64(test, slot->text_bytes, 0);
    CHECK_EQ_MEM(test, slot->text_hash, 32, zero_hash, 32);
    CHECK(test, inbox_bench_tick(&flow_bench, 86400U));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&flow_bench, MAIL_MESSAGE_REMOVED), 1);
}

static bool flow_seed_mail_privacy(void) {
    static const char mail_args[] =
        "{\"site\":\"mail_priv_site\",\"message_id\":\"mail_mid_sentinel_01\",\"time_utc\":1769939900,"
        "\"sender\":\"mail_sender_sentinel_01\",\"thread\":\"mail_thread_sentinel_01\","
        "\"text_blob\":{\"hash\":\"efefefefefefefefefefefefefefefefefefefefefefefefefefefefefefefef\","
        "\"bytes\":32}}";
    static const char mail_inline[] =
        "{\"site\":\"mail_priv_site\",\"message_id\":\"mail_mid_inline_01\",\"time_utc\":1769939900,"
        "\"sender\":\"mail_sender_inline_01\",\"thread\":\"mail_thread_inline_01\","
        "\"text\":\"mail_body_inline_sentinel\"}";
    return inbox_bench_set_submit_settings(&flow_bench, 7, "mail_priv_site") &&
           inbox_bench_submit_call(&flow_bench, 0, 7, mail_args) &&
           inbox_bench_submit_call(&flow_bench, 0, 7, mail_inline);
}

static bool flow_seed_privacy_sources(ctest_t *test) {
    static const char tg_body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":40,\"message\":{\"message_id\":41,\"date\":1769940030,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},"
        "\"text\":\"secret-tg-body-sentinel\"}}]}";
    static const char rev_body[] =
        "{\"reviews\":[{\"reviewId\":\"rv-priv\",\"reviewer\":{\"displayName\":\"Fake Display Sentinel\","
        "\"profilePhotoUrl\":\"https://img.example/fake.png\"},"
        "\"name\":\"accounts/101/locations/202/reviews/rv-priv\",\"starRating\":\"FOUR\","
        "\"comment\":\"secret-review-body-sentinel\","
        "\"reviewReply\":{\"comment\":\"secret-reply-sentinel\"},"
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    static const char hook_body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"hook_acct_page_sentinel\",\"time\":1769940000,"
        "\"messaging\":[{\"sender\":{\"id\":\"hook_guest_dm_sentinel\"},"
        "\"recipient\":{\"id\":\"hook_acct_page_sentinel\"},\"timestamp\":1769940000000,"
        "\"message\":{\"mid\":\"hook_mid_sentinel_01\",\"text\":\"webhook-dm-body-sentinel\"}}],"
        "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"hook_cmt_sentinel_01\","
        "\"post_id\":\"hook_post_sentinel_01\",\"from\":{\"id\":\"hook_guest_cmt_sentinel\"},"
        "\"message\":\"webhook-cmt-body-sentinel\",\"created_time\":1769940000}}]}]}";
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    return answer_tg_body(tg_body, 200, 1) && answer_rev_body(rev_body, 200, 1) &&
           deliver_hook_body(1, hook_body) && flow_seed_mail_privacy();
}

static void t_full_log_lacks_all_text_names_and_tokens(ctest_t *test) {
    static const char *const forbidden[] = {
        "secret-tg-body-sentinel", "secret-review-body-sentinel", "secret-reply-sentinel",
        "Fake Display Sentinel", "fake-access-token", "TELEGRAM_BOT_TOKEN_VALUE",
        "https://img.example/fake.png",
        "webhook-dm-body-sentinel", "webhook-cmt-body-sentinel",
        "hook_guest_dm_sentinel", "hook_guest_cmt_sentinel",
        "hook_acct_page_sentinel", "hook_mid_sentinel_01", "hook_cmt_sentinel_01",
        "hook_post_sentinel_01"};
    static const char *const mail_forbidden[] = {
        "mail_mid_sentinel_01", "mail_sender_sentinel_01", "mail_thread_sentinel_01",
        "mail_mid_inline_01", "mail_sender_inline_01", "mail_thread_inline_01",
        "mail_body_inline_sentinel"};
    CHECK(test, flow_seed_privacy_sources(test));
    for (size_t index = 0; index < sizeof forbidden / sizeof forbidden[0]; index++) {
        CHECK(test, inbox_bench_log_lacks(&flow_bench, forbidden[index]));
    }
    for (size_t index = 0; index < sizeof mail_forbidden / sizeof mail_forbidden[0]; index++) {
        CHECK(test, inbox_bench_emitted_lacks(&flow_bench, mail_forbidden[index]));
    }
    CHECK(test, inbox_bench_log_lacks(&flow_bench, "mail_blob_body_sentinel"));
    CHECK(test, inbox_bench_log_lacks(&flow_bench, "FAKE_MAIL_WORKER_TOKEN"));
}

static bool flow_seed_one_tg_message(ctest_t *test, uint8_t out_msg_id[MAIL_ID_BYTES],
                                     uint8_t out_thread_id[MAIL_ID_BYTES]) {
    static const char body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":90,\"message\":{\"message_id\":91,\"date\":1769940090,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"reply flow fake\"}}]}";
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_tg_body(body, 200, 1));
    if (inbox_bench_mail(&flow_bench)->message_count == 0) return false;
    memcpy(out_msg_id, inbox_bench_mail(&flow_bench)->messages[0].message_id, MAIL_ID_BYTES);
    memcpy(out_thread_id, inbox_bench_mail(&flow_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    return true;
}

static bool flow_draft_model_reply(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_tag,
                                   uint8_t out_reply_id[MAIL_ID_BYTES], mail_reply_draft *out_draft) {
    memset(out_draft, 0, sizeof *out_draft);
    memcpy(out_draft->thread_id, thread_id, MAIL_ID_BYTES);
    memset(out_draft->text_hash, 0xA5, MAIL_HASH_BYTES);
    memset(out_draft->nonce, nonce_tag, MAIL_ID_BYTES);
    out_draft->text_bytes = 48;
    out_draft->author_kind = MAIL_AUTHOR_MODEL;
    out_draft->person = 0;
    if (!mail_replies_derive_id(thread_id, out_draft->nonce, out_reply_id)) return false;
    return inbox_bench_draft_reply(&flow_bench, out_draft);
}

static void t_reply_model_draft_approved_inside_window_sent_marks_answered(ctest_t *test) {
    uint8_t msg_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint8_t far_id[MAIL_HASH_BYTES];
    mail_reply_draft draft;
    mail_reply_approve approve;
    mail_reply_ready ready;
    CHECK(test, flow_seed_one_tg_message(test, msg_id, thread_id));
    CHECK(test, inbox_bench_set_window(&flow_bench, SOURCES_CHANNEL_TELEGRAM, 86400));
    CHECK(test, flow_draft_model_reply(thread_id, 0x11, reply_id, &draft));
    CHECK(test, inbox_bench_tick(&flow_bench, 60));
    memset(&approve, 0, sizeof approve);
    memcpy(approve.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approve.expected_hash, draft.text_hash, MAIL_HASH_BYTES);
    approve.revision = 1;
    approve.person = 7;
    CHECK(test, inbox_bench_approve_reply(&flow_bench, &approve));
    CHECK(test, inbox_bench_last_reply_ready(&flow_bench, &ready));
    CHECK_EQ_U64(test, ready.disclosure, 1);
    CHECK_EQ_U64(test, ready.approved_by, 7);
    memset(far_id, 0xC3, sizeof far_id);
    CHECK(test, inbox_bench_reply_sent(&flow_bench, reply_id, far_id));
    CHECK_EQ_U64(test, mail_replies_find(inbox_bench_replies(&flow_bench), reply_id)->state, 4);
    CHECK_EQ_U64(test, mail_messages_find(inbox_bench_mail(&flow_bench), msg_id)->state, 3);
}

static void t_reply_approval_outside_window_is_refused(ctest_t *test) {
    uint8_t msg_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_draft draft;
    mail_reply_approve approve;
    mail_reply_rejected rejected;
    int64_t expected_close;
    CHECK(test, flow_seed_one_tg_message(test, msg_id, thread_id));
    CHECK(test, inbox_bench_set_window(&flow_bench, SOURCES_CHANNEL_TELEGRAM, 86400));
    expected_close = mail_replies_find_thread(inbox_bench_replies(&flow_bench), thread_id)->last_inbound_utc + 86400;
    CHECK(test, flow_draft_model_reply(thread_id, 0x22, reply_id, &draft));
    CHECK(test, inbox_bench_tick(&flow_bench, 86400));
    memset(&approve, 0, sizeof approve);
    memcpy(approve.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approve.expected_hash, draft.text_hash, MAIL_HASH_BYTES);
    approve.revision = 1;
    approve.person = 7;
    CHECK(test, inbox_bench_approve_reply(&flow_bench, &approve));
    CHECK(test, inbox_bench_last_reply_reject(&flow_bench, &rejected));
    CHECK_EQ_U64(test, rejected.reason, MAIL_REPLY_REJECT_WINDOW_CLOSED);
    CHECK_EQ_I64(test, rejected.detail_utc, expected_close);
    CHECK_EQ_U64(test, mail_replies_find(inbox_bench_replies(&flow_bench), reply_id)->state, 1);
    CHECK_EQ_U64(test, mail_messages_find(inbox_bench_mail(&flow_bench), msg_id)->state, 1);
}

static void t_reply_edit_after_approval_returns_to_drafted(ctest_t *test) {
    uint8_t msg_id[MAIL_ID_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_draft draft;
    mail_reply_approve approve;
    mail_reply_edit edit;
    const mail_reply_slot *slot;
    CHECK(test, flow_seed_one_tg_message(test, msg_id, thread_id));
    CHECK(test, flow_draft_model_reply(thread_id, 0x33, reply_id, &draft));
    memset(&approve, 0, sizeof approve);
    memcpy(approve.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approve.expected_hash, draft.text_hash, MAIL_HASH_BYTES);
    approve.revision = 1;
    approve.person = 7;
    CHECK(test, inbox_bench_approve_reply(&flow_bench, &approve));
    CHECK_EQ_U64(test, mail_replies_find(inbox_bench_replies(&flow_bench), reply_id)->state, 3);
    memset(&edit, 0, sizeof edit);
    memcpy(edit.reply_id, reply_id, MAIL_ID_BYTES);
    memset(edit.text_hash, 0xB6, MAIL_HASH_BYTES);
    edit.text_bytes = 52;
    edit.author_kind = MAIL_AUTHOR_PERSON;
    edit.person = 7;
    CHECK(test, inbox_bench_edit_reply(&flow_bench, &edit));
    slot = mail_replies_find(inbox_bench_replies(&flow_bench), reply_id);
    CHECK_EQ_U64(test, slot->state, 1);
    CHECK_EQ_U64(test, slot->disclosure, 1);
    CHECK_EQ_U64(test, slot->approved_by, 0);
}

static void t_webhook_dm_and_comment_wait_with_windows_and_dedup(ctest_t *test) {
    static const char hook_body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"hook_acct_page_sentinel\",\"time\":1769939900,"
        "\"messaging\":[{\"sender\":{\"id\":\"hook_guest_11\"},"
        "\"recipient\":{\"id\":\"hook_acct_page_sentinel\"},\"timestamp\":1769939910000,"
        "\"message\":{\"mid\":\"hook_mid_11\",\"text\":\"fake webhook dm\"}}],"
        "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"hook_cmt_11\","
        "\"post_id\":\"hook_post_11\",\"from\":{\"id\":\"hook_guest_12\"},"
        "\"message\":\"fake webhook comment\",\"created_time\":1769939920}}]}]}";
    sources_hook_seen dm_seen;
    sources_hook_seen cmt_seen;
    sources_hook_ended ended;
    CHECK(test, open_flow_bench(test));
    CHECK(test, deliver_hook_body(1, hook_body));
    CHECK_EQ_U64(test, mail_messages_waiting(inbox_bench_mail(&flow_bench), 3).new_count, 1);
    CHECK_EQ_U64(test, mail_messages_waiting(inbox_bench_mail(&flow_bench), 4).new_count, 1);
    CHECK(test, inbox_bench_hook_seen_at(&flow_bench, 0, &dm_seen));
    CHECK(test, inbox_bench_hook_seen_at(&flow_bench, 1, &cmt_seen));
    CHECK_EQ_I64(test, dm_seen.window_closes_utc, 1769939910 + 86400);
    CHECK_EQ_I64(test, cmt_seen.window_closes_utc, 1769939920 + 604800);
    CHECK(test, deliver_hook_body(1, hook_body));
    CHECK(test, inbox_bench_last_hook_ended(&flow_bench, &ended));
    CHECK_EQ_U64(test, ended.accepted, 0);
    CHECK_EQ_U64(test, ended.duplicate, 2);
    CHECK_EQ_U64(test, inbox_bench_mail(&flow_bench)->message_count, 2);
}

static void t_webhook_wrong_account_and_malformed_drop_without_records(ctest_t *test) {
    static const char wrong_body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"other_fake_acct\",\"time\":1769939900,"
        "\"messaging\":[{\"sender\":{\"id\":\"hook_guest_13\"},"
        "\"recipient\":{\"id\":\"other_fake_acct\"},\"timestamp\":1769939900000,"
        "\"message\":{\"mid\":\"hook_mid_13\",\"text\":\"wrong acct fake\"}}]}]}";
    sources_hook_ended ended;
    hooks_in_counters totals;
    CHECK(test, open_flow_bench(test));
    CHECK(test, deliver_hook_body(1, wrong_body));
    CHECK(test, inbox_bench_last_hook_ended(&flow_bench, &ended));
    CHECK_EQ_U64(test, ended.accepted, 0);
    CHECK_EQ_U64(test, ended.wrong_account, 1);
    CHECK_EQ_U64(test, ended.malformed, 0);
    CHECK(test, deliver_hook_body(1, "{malformed-json"));
    CHECK(test, inbox_bench_last_hook_ended(&flow_bench, &ended));
    CHECK_EQ_U64(test, ended.accepted, 0);
    CHECK_EQ_U64(test, ended.malformed, 1);
    totals = hooks_in_counters_of(inbox_bench_hooks(&flow_bench));
    CHECK_EQ_U64(test, totals.bodies, 2);
    CHECK_EQ_U64(test, totals.wrong_account, 1);
    CHECK_EQ_U64(test, totals.malformed, 1);
    CHECK_EQ_U64(test, inbox_bench_mail(&flow_bench)->message_count, 0);
}

static void flow_open_webhook_bench(ctest_t *test) {
    CHECK(test, inbox_bench_open(&flow_bench, EVWIRE_STRICT, &flow_report));
    CHECK(test, inbox_bench_start(&flow_bench));
    CHECK(test, inbox_bench_seed_owner(&flow_bench, "owner-flow@example.invalid"));
    CHECK(test, inbox_bench_add_person(&flow_bench, 1, "Owner Flow", "owner-flow@example.invalid"));
    CHECK(test, inbox_bench_enable_sources(&flow_bench));
}

static bool flow_seed_webhook_dm_with_split_windows(ctest_t *test, uint8_t out_thread_id[MAIL_ID_BYTES],
                                                    uint8_t out_reply_id[MAIL_ID_BYTES],
                                                    mail_reply_draft *out_draft) {
    static const inbox_bench_hook_account hook_accounts[] = {{.product = 1, .account_id = "hook_acct_win_1"}};
    static const inbox_bench_hook_cfg hook_cfg = {
        .dm_window_s = 3600, .comment_window_s = 604800, .accounts = hook_accounts, .count = 1};
    static const char dm_body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"hook_acct_win_1\",\"time\":1769939400,"
        "\"messaging\":[{\"sender\":{\"id\":\"hook_guest_win\"},"
        "\"recipient\":{\"id\":\"hook_acct_win_1\"},\"timestamp\":1769939400000,"
        "\"message\":{\"mid\":\"hook_mid_win_1\",\"text\":\"window flow fake\"}}]}]}";
    sources_hook_seen seen;
    flow_open_webhook_bench(test);
    CHECK(test, inbox_bench_set_hook_settings(&flow_bench, &hook_cfg));
    CHECK(test, inbox_bench_set_window(&flow_bench, 3, 86400));
    CHECK(test, deliver_hook_body(1, dm_body));
    CHECK(test, inbox_bench_hook_seen_at(&flow_bench, 0, &seen));
    CHECK_EQ_I64(test, seen.window_closes_utc, 1769943000);
    if (inbox_bench_mail(&flow_bench)->message_count != 1) return false;
    memcpy(out_thread_id, inbox_bench_mail(&flow_bench)->messages[0].thread_id, MAIL_ID_BYTES);
    return flow_draft_model_reply(out_thread_id, 0x44, out_reply_id, out_draft);
}

static void t_webhook_dm_reply_record_window_wins_inside_close(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_draft draft;
    mail_reply_approve approve;
    mail_reply_ready ready;
    CHECK(test, flow_seed_webhook_dm_with_split_windows(test, thread_id, reply_id, &draft));
    CHECK(test, inbox_bench_tick(&flow_bench, 2999));
    memset(&approve, 0, sizeof approve);
    memcpy(approve.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approve.expected_hash, draft.text_hash, MAIL_HASH_BYTES);
    approve.revision = 1;
    approve.person = 9;
    CHECK(test, inbox_bench_approve_reply(&flow_bench, &approve));
    CHECK(test, inbox_bench_last_reply_ready(&flow_bench, &ready));
    CHECK_EQ_U64(test, ready.channel, 3);
    CHECK_EQ_U64(test, ready.disclosure, 1);
    CHECK_EQ_U64(test, ready.approved_by, 9);
}

static void t_webhook_dm_reply_refused_one_second_after_window_closes(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_draft draft;
    mail_reply_approve approve;
    mail_reply_rejected rejected;
    CHECK(test, flow_seed_webhook_dm_with_split_windows(test, thread_id, reply_id, &draft));
    CHECK(test, inbox_bench_tick(&flow_bench, 3001));
    memset(&approve, 0, sizeof approve);
    memcpy(approve.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approve.expected_hash, draft.text_hash, MAIL_HASH_BYTES);
    approve.revision = 1;
    approve.person = 9;
    CHECK(test, inbox_bench_approve_reply(&flow_bench, &approve));
    CHECK(test, inbox_bench_last_reply_reject(&flow_bench, &rejected));
    CHECK_EQ_U64(test, rejected.reason, MAIL_REPLY_REJECT_RECORD_WINDOW_CLOSED);
    CHECK_EQ_I64(test, rejected.detail_utc, 1769943000);
    CHECK_EQ_U64(test, mail_replies_find(inbox_bench_replies(&flow_bench), reply_id)->state, 1);
}

CTEST_SUITE("inbox_flow",
            {"telegram_poll_two_allowed_one_dropped_offset_once", t_telegram_poll_two_allowed_one_dropped_offset_once},
            {"review_and_edit_share_one_thread_with_two_records", t_review_and_edit_share_one_thread_with_two_records},
            {"person_marks_seen_and_answered_update_waiting", t_person_marks_seen_and_answered_update_waiting},
            {"retention_sweep_removes_text_refs_and_keeps_records", t_retention_sweep_removes_text_refs_and_keeps_records},
            {"full_log_lacks_all_text_names_and_tokens", t_full_log_lacks_all_text_names_and_tokens},
            {"reply_model_draft_approved_inside_window_sent_marks_answered", t_reply_model_draft_approved_inside_window_sent_marks_answered},
            {"reply_approval_outside_window_is_refused", t_reply_approval_outside_window_is_refused},
            {"reply_edit_after_approval_returns_to_drafted", t_reply_edit_after_approval_returns_to_drafted},
            {"webhook_dm_and_comment_wait_with_windows_and_dedup", t_webhook_dm_and_comment_wait_with_windows_and_dedup},
            {"webhook_wrong_account_and_malformed_drop_without_records", t_webhook_wrong_account_and_malformed_drop_without_records},
            {"webhook_dm_reply_record_window_wins_inside_close", t_webhook_dm_reply_record_window_wins_inside_close},
            {"webhook_dm_reply_refused_one_second_after_window_closes", t_webhook_dm_reply_refused_one_second_after_window_closes})
