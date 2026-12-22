#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_settings_snapshot;

static void replies_refusal_settings_save(void) {
    memcpy(&replies_refusal_settings_snapshot, replies_bench_book(), sizeof replies_refusal_settings_snapshot);
}

static void replies_refusal_settings_check_ignored(ctest_t *test, uint16_t kind, const void *payload,
                                                   uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_settings_save();
    CHECK(test, replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_settings_snapshot, sizeof replies_refusal_settings_snapshot,
                 replies_bench_book(), sizeof replies_refusal_settings_snapshot);
}

static void replies_refusal_settings_check_layout(ctest_t *test, uint16_t kind, const void *payload,
                                                  uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_settings_save();
    CHECK(test, !replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_settings_snapshot, sizeof replies_refusal_settings_snapshot,
                 replies_bench_book(), sizeof replies_refusal_settings_snapshot);
}

static mail_retention_set replies_refusal_settings_make_retention(void) {
    mail_retention_set retention;
    memset(&retention, 0, sizeof retention);
    retention.open_days = 20;
    retention.closed_days = 10;
    retention.channel = 1;
    return retention;
}

static bool replies_refusal_settings_seed_draft(uint8_t out_id[16]) {
    mail_reply_draft draft;
    memset(&draft, 0, sizeof draft);
    replies_bench_id(draft.thread_id, 0x7A, 1);
    replies_bench_hash(draft.text_hash, 0xD9, 1);
    replies_bench_id(draft.nonce, 0xAC, 1);
    draft.text_bytes = 64;
    draft.author_kind = MAIL_AUTHOR_PERSON;
    draft.person = 5;
    if (!replies_bench_open()) return false;
    if (!replies_bench_seed_inbound(1, 1, 1, 1)) return false;
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static mail_thread_erased replies_refusal_settings_make_erased(void) {
    mail_thread_erased erased;
    memset(&erased, 0, sizeof erased);
    replies_bench_id(erased.thread_id, 0x7A, 1);
    erased.erased_utc = replies_bench_now_sec();
    erased.person = 1;
    return erased;
}

static void t_replies_refusal_retention_wrong_channel_ignored(ctest_t *test) {
    mail_retention_set retention = replies_refusal_settings_make_retention();
    retention.channel = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_fold_retention(1, 10, 5));
    replies_refusal_settings_check_ignored(test, MAIL_RETENTION_SET, &retention, sizeof retention);
}

static void t_replies_refusal_retention_open_days_zero_ignored(ctest_t *test) {
    mail_retention_set retention = replies_refusal_settings_make_retention();
    retention.open_days = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_fold_retention(1, 10, 5));
    replies_refusal_settings_check_ignored(test, MAIL_RETENTION_SET, &retention, sizeof retention);
}

static void t_replies_refusal_retention_open_days_above_max_ignored(ctest_t *test) {
    mail_retention_set retention = replies_refusal_settings_make_retention();
    retention.open_days = 366;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_fold_retention(1, 10, 5));
    replies_refusal_settings_check_ignored(test, MAIL_RETENTION_SET, &retention, sizeof retention);
}

static void t_replies_refusal_retention_closed_days_zero_ignored(ctest_t *test) {
    mail_retention_set retention = replies_refusal_settings_make_retention();
    retention.closed_days = 0;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_fold_retention(1, 10, 5));
    replies_refusal_settings_check_ignored(test, MAIL_RETENTION_SET, &retention, sizeof retention);
}

static void t_replies_refusal_retention_closed_days_above_max_ignored(ctest_t *test) {
    mail_retention_set retention = replies_refusal_settings_make_retention();
    retention.closed_days = 366;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_fold_retention(1, 10, 5));
    replies_refusal_settings_check_ignored(test, MAIL_RETENTION_SET, &retention, sizeof retention);
}

static void t_replies_refusal_retention_reserved_nonzero_refused_by_layout(ctest_t *test) {
    mail_retention_set retention = replies_refusal_settings_make_retention();
    retention.reserved[0] = 1;
    CHECK(test, replies_bench_open());
    CHECK(test, replies_bench_fold_retention(1, 10, 5));
    replies_refusal_settings_check_layout(test, MAIL_RETENTION_SET, &retention, sizeof retention);
}

static void t_replies_refusal_thread_erased_zero_thread_id_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_thread_erased erased = replies_refusal_settings_make_erased();
    memset(erased.thread_id, 0, sizeof erased.thread_id);
    CHECK(test, replies_refusal_settings_seed_draft(reply_id));
    replies_refusal_settings_check_ignored(test, MAIL_THREAD_ERASED, &erased, sizeof erased);
}

static void t_replies_refusal_thread_erased_person_zero_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_thread_erased erased = replies_refusal_settings_make_erased();
    erased.person = 0;
    CHECK(test, replies_refusal_settings_seed_draft(reply_id));
    replies_refusal_settings_check_ignored(test, MAIL_THREAD_ERASED, &erased, sizeof erased);
}

static void t_replies_refusal_thread_erased_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_thread_erased erased = replies_refusal_settings_make_erased();
    erased.reserved[0] = 1;
    CHECK(test, replies_refusal_settings_seed_draft(reply_id));
    replies_refusal_settings_check_layout(test, MAIL_THREAD_ERASED, &erased, sizeof erased);
}

CTEST_SUITE("replies_refusal_settings",
            {"retention_wrong_channel_ignored", t_replies_refusal_retention_wrong_channel_ignored},
            {"retention_open_days_zero_ignored", t_replies_refusal_retention_open_days_zero_ignored},
            {"retention_open_days_above_max_ignored", t_replies_refusal_retention_open_days_above_max_ignored},
            {"retention_closed_days_zero_ignored", t_replies_refusal_retention_closed_days_zero_ignored},
            {"retention_closed_days_above_max_ignored",
             t_replies_refusal_retention_closed_days_above_max_ignored},
            {"retention_reserved_nonzero_refused_by_layout",
             t_replies_refusal_retention_reserved_nonzero_refused_by_layout},
            {"thread_erased_zero_thread_id_ignored", t_replies_refusal_thread_erased_zero_thread_id_ignored},
            {"thread_erased_person_zero_ignored", t_replies_refusal_thread_erased_person_zero_ignored},
            {"thread_erased_reserved_nonzero_refused_by_layout",
             t_replies_refusal_thread_erased_reserved_nonzero_refused_by_layout})
