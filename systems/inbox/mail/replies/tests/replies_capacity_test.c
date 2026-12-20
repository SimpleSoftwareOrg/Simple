#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_reply_draft replies_cap_make_draft(uint32_t thread_num, uint32_t nonce_num, uint32_t text_num) {
    mail_reply_draft req;
    memset(&req, 0, sizeof req);
    replies_bench_id(req.thread_id, 0x7A, thread_num);
    replies_bench_hash(req.text_hash, 0xD1, text_num);
    replies_bench_id(req.nonce, 0xA3, nonce_num);
    req.text_bytes = 64;
    req.author_kind = MAIL_AUTHOR_PERSON;
    req.person = 11;
    return req;
}

static bool replies_cap_approve_current(const uint8_t reply_id[16], uint32_t person) {
    const mail_reply_slot *slot = mail_replies_find(replies_bench_book(), reply_id);
    mail_reply_approve req;
    if (slot == NULL) return false;
    memset(&req, 0, sizeof req);
    memcpy(req.reply_id, reply_id, 16);
    memcpy(req.expected_hash, slot->text_hash, 32);
    req.revision = slot->revision;
    req.person = person;
    return replies_bench_approve(&req);
}

static void t_replies_limits_and_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_REPLIES_CAP, 256);
    CHECK_EQ_U64(test, MAIL_REPLIES_THREADS_CAP, 256);
    CHECK_EQ_U64(test, MAIL_REPLIES_MARK_BATCH, 8);
    CHECK_EQ_U64(test, MAIL_REPLIES_WINDOW_DEFAULT_S, 0);
    CHECK_EQ_U64(test, MAIL_REPLIES_SWEEP_MAX, 32);
    CHECK_EQ_U64(test, MAIL_REPLIES_REMOVED_HASHES_CAP, 1024);
    CHECK_EQ_U64(test, MAIL_REPLIES_DRAFT_MAX_DAYS, 7);
    CHECK_EQ_U64(test, MAIL_REPLIES_APPROVED_MAX_DAYS, 90);
    CHECK_EQ_U64(test, MAIL_REPLIES_DISCLOSURE_VERSION, 1);
    CHECK_EQ_U64(test, sizeof(mail_reply_slot), 224);
    CHECK_EQ_U64(test, sizeof(mail_reply_inbound_ref), 64);
    CHECK_EQ_U64(test, sizeof(mail_reply_thread_slot), 640);
    CHECK_EQ_U64(test, sizeof(mail_reply_window_slot), 8);
    CHECK_EQ_U64(test, sizeof(mail_reply_pending_ext), 72);
    CHECK_EQ_U64(test, sizeof(mail_reply_retention_slot), 8);
    CHECK_EQ_U64(test, sizeof(mail_reply_removal_item), 64);
    CHECK_EQ_U64(test, sizeof(mail_replies_book), 254312);
    for (uint8_t reason = 0; reason <= 17; reason++) {
        const char *text = mail_replies_reason_text(reason);
        CHECK(test, text != NULL && text[0] != '\0');
    }
}

static bool replies_cap_draft_and_id(uint32_t thread_num, uint32_t nonce_num, uint8_t out_id[16]) {
    mail_reply_draft draft = replies_cap_make_draft(thread_num, nonce_num, nonce_num);
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static bool replies_cap_seed_full_open(void) {
    if (!replies_bench_open()) return false;
    if (!replies_bench_seed_inbound(1, 1, 1, 1)) return false;
    for (uint32_t index = 1; index <= 256; index++) {
        mail_reply_draft draft = replies_cap_make_draft(1, index, index);
        if (!replies_bench_draft(&draft)) return false;
    }
    return true;
}

static void t_replies_one_in_flight_per_thread(ctest_t *test) {
    uint8_t first_id[16];
    uint8_t second_id[16];
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    CHECK(test, replies_cap_draft_and_id(1, 1, first_id));
    CHECK(test, replies_cap_approve_current(first_id, 5));
    CHECK(test, replies_cap_draft_and_id(1, 2, second_id));
    CHECK(test, replies_cap_approve_current(second_id, 5));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_IN_FLIGHT);
    CHECK(test, replies_bench_send_outcome_sent(first_id, 10));
    CHECK(test, replies_cap_approve_current(second_id, 5));
    CHECK_EQ_U64(test, replies_bench_count_output(MAIL_REPLY_READY), 1);
}

static void t_replies_full_open_refuses_257th_draft(ctest_t *test) {
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_seed_inbound(1, 1, 1, 1));
    for (uint32_t index = 1; index <= 256; index++) {
        mail_reply_draft draft = replies_cap_make_draft(1, index, index);
        CHECK(test, replies_bench_draft(&draft));
    }
    CHECK_EQ_U64(test, replies_bench_book()->open_count, 256);
    CHECK_EQ_U64(test, replies_bench_book()->reply_count, 256);
    mail_reply_draft extra = replies_cap_make_draft(1, 257, 257);
    CHECK(test, replies_bench_draft(&extra));
    CHECK_EQ_U64(test, replies_bench_last_reject(NULL), MAIL_REPLY_REJECT_FULL);
    CHECK_EQ_U64(test, replies_bench_book()->open_count, 256);
}

static bool replies_cap_id_for_nonce(uint32_t nonce_num, uint8_t out_id[16]) {
    mail_reply_draft draft = replies_cap_make_draft(1, nonce_num, nonce_num);
    return mail_replies_derive_id(draft.thread_id, draft.nonce, out_id);
}

static bool replies_cap_prepare_eviction(uint8_t first_id[16], uint8_t second_id[16], uint8_t third_id[16]) {
    if (!replies_cap_seed_full_open()) return false;
    if (!replies_cap_id_for_nonce(1, first_id)) return false;
    if (!replies_cap_id_for_nonce(2, second_id)) return false;
    if (!replies_cap_id_for_nonce(257, third_id)) return false;
    if (!replies_bench_withdraw(second_id, 7)) return false;
    replies_bench_advance_seconds(10);
    return replies_bench_withdraw(first_id, 7);
}

static void t_replies_closed_evicted_oldest_first(ctest_t *test) {
    uint8_t first_id[16];
    uint8_t second_id[16];
    uint8_t third_id[16];
    mail_reply_draft third = replies_cap_make_draft(1, 257, 257);
    CHECK(test, replies_cap_prepare_eviction(first_id, second_id, third_id));
    CHECK_EQ_U64(test, replies_bench_book()->open_count, 254);
    CHECK(test, replies_bench_draft(&third));
    CHECK_EQ_U64(test, replies_bench_book()->evicted_count, 1);
    CHECK(test, mail_replies_find(replies_bench_book(), second_id) == NULL);
    CHECK(test, mail_replies_find(replies_bench_book(), first_id) != NULL);
    CHECK(test, mail_replies_find(replies_bench_book(), third_id) != NULL);
}

static void t_replies_window_set_rejects_bad_channel_and_over_max(ctest_t *test) {
    CHECK(test, replies_bench_open());
    CHECK(test, !replies_bench_set_window(0, 86400));
    CHECK(test, !replies_bench_set_window(17, 86400));
    CHECK(test, !replies_bench_set_window(1, 31536001));
    CHECK(test, replies_bench_set_window(1, 31536000));
    CHECK_EQ_U64(test, mail_replies_window_s(replies_bench_book(), 1), 31536000);
}

CTEST_SUITE("replies_capacity",
            {"limits_and_sizes_pinned", t_replies_limits_and_sizes_pinned},
            {"one_in_flight_per_thread", t_replies_one_in_flight_per_thread},
            {"full_open_refuses_257th_draft", t_replies_full_open_refuses_257th_draft},
            {"closed_evicted_oldest_first", t_replies_closed_evicted_oldest_first},
            {"window_set_rejects_bad_channel_and_over_max", t_replies_window_set_rejects_bad_channel_and_over_max})
