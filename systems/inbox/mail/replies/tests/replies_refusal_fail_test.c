#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/replies/tests/replies_bench.h"

static mail_replies_book replies_refusal_fail_snapshot;

static void replies_refusal_fail_save(void) {
    memcpy(&replies_refusal_fail_snapshot, replies_bench_book(), sizeof replies_refusal_fail_snapshot);
}

static void replies_refusal_fail_check_ignored(ctest_t *test, uint16_t kind, const void *payload,
                                                  uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_fail_save();
    CHECK(test, replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_fail_snapshot, sizeof replies_refusal_fail_snapshot,
                 replies_bench_book(), sizeof replies_refusal_fail_snapshot);
}

static void replies_refusal_fail_check_layout(ctest_t *test, uint16_t kind, const void *payload,
                                                 uint32_t length) {
    uint32_t before = replies_bench_outputs();
    replies_refusal_fail_save();
    CHECK(test, !replies_bench_fold_stored(kind, payload, length));
    CHECK_EQ_U64(test, replies_bench_outputs(), before);
    CHECK_EQ_MEM(test, &replies_refusal_fail_snapshot, sizeof replies_refusal_fail_snapshot,
                 replies_bench_book(), sizeof replies_refusal_fail_snapshot);
}

static bool replies_refusal_fail_seed_draft(uint8_t out_id[16]) {
    mail_reply_draft draft;
    memset(&draft, 0, sizeof draft);
    replies_bench_id(draft.thread_id, 0x7A, 1);
    replies_bench_hash(draft.text_hash, 0xDF, 1);
    replies_bench_id(draft.nonce, 0xAF, 1);
    draft.text_bytes = 64;
    draft.author_kind = MAIL_AUTHOR_PERSON;
    draft.person = 5;
    if (!replies_bench_open()) return false;
    if (!replies_bench_seed_inbound(1, 1, 1, 1)) return false;
    if (!mail_replies_derive_id(draft.thread_id, draft.nonce, out_id)) return false;
    return replies_bench_draft(&draft);
}

static bool replies_refusal_fail_fold_approved(const uint8_t reply_id[16]) {
    const mail_reply_slot *slot = mail_replies_find(replies_bench_book(), reply_id);
    mail_reply_approved approved;
    memset(&approved, 0, sizeof approved);
    if (slot == NULL) return false;
    memcpy(approved.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approved.approved_hash, slot->text_hash, MAIL_HASH_BYTES);
    approved.approved_utc = replies_bench_now_sec();
    approved.revision = slot->revision;
    approved.person = 5;
    approved.disclosure = slot->disclosure;
    return replies_bench_fold_stored(MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static mail_reply_ready replies_refusal_fail_make_ready(const uint8_t reply_id[16]) {
    const mail_reply_slot *slot = mail_replies_find(replies_bench_book(), reply_id);
    mail_reply_ready ready;
    memset(&ready, 0, sizeof ready);
    if (slot == NULL) return ready;
    memcpy(ready.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(ready.thread_id, slot->thread_id, MAIL_ID_BYTES);
    memcpy(ready.recipient_mark_hash, slot->recipient_mark_hash, MAIL_HASH_BYTES);
    memcpy(ready.text_hash, slot->text_hash, MAIL_HASH_BYTES);
    ready.ready_utc = replies_bench_now_sec();
    ready.revision = slot->revision;
    ready.text_bytes = slot->text_bytes;
    ready.approved_by = slot->approved_by;
    ready.channel = slot->channel;
    ready.disclosure = slot->disclosure;
    return ready;
}

static bool replies_refusal_fail_fold_ready(const uint8_t reply_id[16]) {
    if (!replies_refusal_fail_fold_approved(reply_id)) return false;
    mail_reply_ready ready = replies_refusal_fail_make_ready(reply_id);
    return replies_bench_fold_stored(MAIL_REPLY_READY, &ready, sizeof ready);
}

static bool replies_refusal_fail_fold_unknown(const uint8_t reply_id[16], uint8_t reason) {
    mail_reply_unknown unknown;
    memset(&unknown, 0, sizeof unknown);
    memcpy(unknown.reply_id, reply_id, MAIL_ID_BYTES);
    unknown.unknown_utc = replies_bench_now_sec();
    unknown.reason = reason;
    return replies_bench_fold_stored(MAIL_REPLY_UNKNOWN, &unknown, sizeof unknown);
}

static bool replies_refusal_fail_make_unknown_state(const uint8_t reply_id[16]) {
    return replies_refusal_fail_fold_ready(reply_id) &&
           replies_refusal_fail_fold_unknown(reply_id, MAIL_REPLY_UNK_TIMEOUT);
}

static mail_reply_failed replies_refusal_fail_make_failed(const uint8_t reply_id[16], uint8_t reason) {
    mail_reply_failed failed;
    memset(&failed, 0, sizeof failed);
    memcpy(failed.reply_id, reply_id, MAIL_ID_BYTES);
    failed.failed_utc = replies_bench_now_sec();
    failed.reason = reason;
    return failed;
}

static mail_reply_unknown replies_refusal_fail_make_unknown(const uint8_t reply_id[16], uint8_t reason) {
    mail_reply_unknown unknown;
    memset(&unknown, 0, sizeof unknown);
    memcpy(unknown.reply_id, reply_id, MAIL_ID_BYTES);
    unknown.unknown_utc = replies_bench_now_sec();
    unknown.reason = reason;
    return unknown;
}

static mail_reply_resolved replies_refusal_fail_make_resolved(const uint8_t reply_id[16], uint32_t person,
                                                                 uint8_t resolution) {
    mail_reply_resolved resolved;
    memset(&resolved, 0, sizeof resolved);
    memcpy(resolved.reply_id, reply_id, MAIL_ID_BYTES);
    replies_bench_hash(resolved.far_id_hash, 0xF5, 1);
    resolved.resolved_utc = replies_bench_now_sec();
    resolved.person = person;
    resolved.resolution = resolution;
    return resolved;
}

static void t_replies_refusal_failed_fold_not_found_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_failed failed;
    replies_bench_id(reply_id, 0xCE, 80);
    failed = replies_refusal_fail_make_failed(reply_id, MAIL_REPLY_FAIL_REFUSED);
    CHECK(test, replies_bench_open());
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_FAILED, &failed, sizeof failed);
}

static void t_replies_refusal_failed_fold_not_ready_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_failed failed;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    failed = replies_refusal_fail_make_failed(reply_id, MAIL_REPLY_FAIL_REFUSED);
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_FAILED, &failed, sizeof failed);
}

static void t_replies_refusal_failed_fold_reason_zero_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_failed failed;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_fold_ready(reply_id));
    failed = replies_refusal_fail_make_failed(reply_id, 0);
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_FAILED, &failed, sizeof failed);
}

static void t_replies_refusal_failed_fold_reason_above_max_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_failed failed;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_fold_ready(reply_id));
    failed = replies_refusal_fail_make_failed(reply_id, 7);
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_FAILED, &failed, sizeof failed);
}

static void t_replies_refusal_failed_fold_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_failed failed;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_fold_ready(reply_id));
    failed = replies_refusal_fail_make_failed(reply_id, MAIL_REPLY_FAIL_REFUSED);
    failed.reserved[0] = 1;
    replies_refusal_fail_check_layout(test, MAIL_REPLY_FAILED, &failed, sizeof failed);
}

static void t_replies_refusal_failed_too_long_with_reason_one_accepted(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_failed failed;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_fold_ready(reply_id));
    failed = replies_refusal_fail_make_failed(reply_id, MAIL_REPLY_FAIL_REFUSED);
    CHECK(test, replies_bench_fold_stored(MAIL_REPLY_FAILED_TOO_LONG, &failed, sizeof failed));
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->state, MAIL_REPLY_STATE_FAILED);
    CHECK_EQ_U64(test, mail_replies_find(replies_bench_book(), reply_id)->fail_reason, MAIL_REPLY_FAIL_REFUSED);
}

static void t_replies_refusal_unknown_fold_not_found_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unknown unknown;
    replies_bench_id(reply_id, 0xCE, 90);
    unknown = replies_refusal_fail_make_unknown(reply_id, MAIL_REPLY_UNK_TIMEOUT);
    CHECK(test, replies_bench_open());
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_UNKNOWN, &unknown, sizeof unknown);
}

static void t_replies_refusal_unknown_fold_not_ready_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unknown unknown;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    unknown = replies_refusal_fail_make_unknown(reply_id, MAIL_REPLY_UNK_TIMEOUT);
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_UNKNOWN, &unknown, sizeof unknown);
}

static void t_replies_refusal_unknown_fold_reason_zero_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unknown unknown;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_fold_ready(reply_id));
    unknown = replies_refusal_fail_make_unknown(reply_id, 0);
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_UNKNOWN, &unknown, sizeof unknown);
}

static void t_replies_refusal_unknown_fold_reason_above_max_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unknown unknown;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_fold_ready(reply_id));
    unknown = replies_refusal_fail_make_unknown(reply_id, 6);
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_UNKNOWN, &unknown, sizeof unknown);
}

static void t_replies_refusal_unknown_fold_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_unknown unknown;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_fold_ready(reply_id));
    unknown = replies_refusal_fail_make_unknown(reply_id, MAIL_REPLY_UNK_TIMEOUT);
    unknown.reserved[0] = 1;
    replies_refusal_fail_check_layout(test, MAIL_REPLY_UNKNOWN, &unknown, sizeof unknown);
}

static void t_replies_refusal_resolved_fold_not_found_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_resolved resolved;
    replies_bench_id(reply_id, 0xCE, 100);
    resolved = replies_refusal_fail_make_resolved(reply_id, 7, MAIL_RESOLVE_SENT);
    CHECK(test, replies_bench_open());
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_RESOLVED, &resolved, sizeof resolved);
}

static void t_replies_refusal_resolved_fold_not_unknown_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_resolved resolved;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    resolved = replies_refusal_fail_make_resolved(reply_id, 7, MAIL_RESOLVE_SENT);
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_RESOLVED, &resolved, sizeof resolved);
}

static void t_replies_refusal_resolved_fold_person_zero_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_resolved resolved;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_make_unknown_state(reply_id));
    resolved = replies_refusal_fail_make_resolved(reply_id, 0, MAIL_RESOLVE_SENT);
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_RESOLVED, &resolved, sizeof resolved);
}

static void t_replies_refusal_resolved_fold_resolution_zero_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_resolved resolved;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_make_unknown_state(reply_id));
    resolved = replies_refusal_fail_make_resolved(reply_id, 7, 0);
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_RESOLVED, &resolved, sizeof resolved);
}

static void t_replies_refusal_resolved_fold_resolution_above_max_ignored(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_resolved resolved;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_make_unknown_state(reply_id));
    resolved = replies_refusal_fail_make_resolved(reply_id, 7, 3);
    replies_refusal_fail_check_ignored(test, MAIL_REPLY_RESOLVED, &resolved, sizeof resolved);
}

static void t_replies_refusal_resolved_fold_reserved_nonzero_refused_by_layout(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_resolved resolved;
    CHECK(test, replies_refusal_fail_seed_draft(reply_id));
    CHECK(test, replies_refusal_fail_make_unknown_state(reply_id));
    resolved = replies_refusal_fail_make_resolved(reply_id, 7, MAIL_RESOLVE_SENT);
    resolved.reserved[0] = 1;
    replies_refusal_fail_check_layout(test, MAIL_REPLY_RESOLVED, &resolved, sizeof resolved);
}

CTEST_SUITE("replies_refusal_fail",
            {"failed_fold_not_found_ignored", t_replies_refusal_failed_fold_not_found_ignored},
            {"failed_fold_not_ready_ignored", t_replies_refusal_failed_fold_not_ready_ignored},
            {"failed_fold_reason_zero_ignored", t_replies_refusal_failed_fold_reason_zero_ignored},
            {"failed_fold_reason_above_max_ignored", t_replies_refusal_failed_fold_reason_above_max_ignored},
            {"failed_fold_reserved_nonzero_refused_by_layout", t_replies_refusal_failed_fold_reserved_nonzero_refused_by_layout},
            {"failed_too_long_with_reason_one_accepted", t_replies_refusal_failed_too_long_with_reason_one_accepted},
            {"unknown_fold_not_found_ignored", t_replies_refusal_unknown_fold_not_found_ignored},
            {"unknown_fold_not_ready_ignored", t_replies_refusal_unknown_fold_not_ready_ignored},
            {"unknown_fold_reason_zero_ignored", t_replies_refusal_unknown_fold_reason_zero_ignored},
            {"unknown_fold_reason_above_max_ignored", t_replies_refusal_unknown_fold_reason_above_max_ignored},
            {"unknown_fold_reserved_nonzero_refused_by_layout", t_replies_refusal_unknown_fold_reserved_nonzero_refused_by_layout},
            {"resolved_fold_not_found_ignored", t_replies_refusal_resolved_fold_not_found_ignored},
            {"resolved_fold_not_unknown_ignored", t_replies_refusal_resolved_fold_not_unknown_ignored},
            {"resolved_fold_person_zero_ignored", t_replies_refusal_resolved_fold_person_zero_ignored},
            {"resolved_fold_resolution_zero_ignored", t_replies_refusal_resolved_fold_resolution_zero_ignored},
            {"resolved_fold_resolution_above_max_ignored", t_replies_refusal_resolved_fold_resolution_above_max_ignored},
            {"resolved_fold_reserved_nonzero_refused_by_layout", t_replies_refusal_resolved_fold_reserved_nonzero_refused_by_layout}
)
