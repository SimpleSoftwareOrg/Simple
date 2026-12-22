#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_ask/tests/inbox_ask_bench.h"

static inbox_ask_bench inbox_ask_reply_ref_b;
static char inbox_ask_reply_ref_args[512];

typedef struct inbox_ask_reply_ref_want {
    uint8_t outcome;
    uint8_t audit;
    uint8_t reason;
    uint8_t reserved;
} inbox_ask_reply_ref_want;

static bool inbox_ask_reply_ref_seed_owner(void) {
    if (!inbox_ask_bench_open(&inbox_ask_reply_ref_b)) return false;
    if (!inbox_ask_bench_seed_owner(&inbox_ask_reply_ref_b, "owner-fake@example.invalid")) return false;
    if (!inbox_ask_bench_add_person(&inbox_ask_reply_ref_b, 1, "Owner", "owner-fake@example.invalid")) return false;
    return inbox_ask_bench_add_person(&inbox_ask_reply_ref_b, 3, "Resp", "resp-fake@example.invalid");
}

static bool inbox_ask_reply_ref_seed_thread(uint8_t thread_id[MAIL_ID_BYTES]) {
    if (!inbox_ask_reply_ref_seed_owner()) return false;
    if (!inbox_ask_bench_receive(&inbox_ask_reply_ref_b, 1, 0x51, thread_id)) return false;
    return inbox_ask_bench_grant(&inbox_ask_reply_ref_b, 3, thread_id, 1);
}

static void inbox_ask_reply_ref_expect(ctest_t *test, const inbox_ask_reply_ref_want *want,
                                       uint32_t action_before) {
    mail_inbox_answered answered;
    mail_inbox_viewed viewed;
    CHECK(test, inbox_ask_bench_last_answered(&answered));
    CHECK_EQ_U64(test, answered.outcome, want->outcome);
    CHECK_EQ_U64(test, answered.reply_reason, want->reason);
    CHECK(test, inbox_ask_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, want->audit);
    CHECK_EQ_U64(test, inbox_ask_bench_action_count(), action_before);
}

static bool inbox_ask_reply_ref_reply_id(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_byte,
                                         uint8_t reply_id[MAIL_ID_BYTES]) {
    uint8_t nonce[MAIL_ID_BYTES];
    memset(nonce, nonce_byte, sizeof nonce);
    return mail_replies_derive_id(thread_id, nonce, reply_id);
}

static void inbox_ask_reply_ref_format_draft(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_byte,
                                             uint8_t hash_byte, char *out) {
    char thread_hex[33];
    char nonce_hex[33];
    char hash_hex[65];
    uint8_t nonce[MAIL_ID_BYTES];
    uint8_t hash[MAIL_HASH_BYTES];
    memset(nonce, nonce_byte, sizeof nonce);
    memset(hash, hash_byte, sizeof hash);
    inbox_ask_bench_hex(thread_id, MAIL_ID_BYTES, thread_hex);
    inbox_ask_bench_hex(nonce, MAIL_ID_BYTES, nonce_hex);
    inbox_ask_bench_hex(hash, MAIL_HASH_BYTES, hash_hex);
    strcpy(out, "{\"thread_id\":\"");
    strcat(out, thread_hex);
    strcat(out, "\",\"nonce\":\"");
    strcat(out, nonce_hex);
    strcat(out, "\",\"text_blob\":{\"hash\":\"");
    strcat(out, hash_hex);
    strcat(out, "\",\"bytes\":40}}");
}

static void inbox_ask_reply_ref_format_rewrite(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t hash_byte,
                                               char *out) {
    char reply_hex[33];
    char hash_hex[65];
    uint8_t hash[MAIL_HASH_BYTES];
    memset(hash, hash_byte, sizeof hash);
    inbox_ask_bench_hex(reply_id, MAIL_ID_BYTES, reply_hex);
    inbox_ask_bench_hex(hash, MAIL_HASH_BYTES, hash_hex);
    strcpy(out, "{\"reply_id\":\"");
    strcat(out, reply_hex);
    strcat(out, "\",\"text_blob\":{\"hash\":\"");
    strcat(out, hash_hex);
    strcat(out, "\",\"bytes\":42}}");
}

static void inbox_ask_reply_ref_format_approve(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t hash_byte,
                                               const char *rev, char *out) {
    char reply_hex[33];
    char hash_hex[65];
    uint8_t hash[MAIL_HASH_BYTES];
    memset(hash, hash_byte, sizeof hash);
    inbox_ask_bench_hex(reply_id, MAIL_ID_BYTES, reply_hex);
    inbox_ask_bench_hex(hash, MAIL_HASH_BYTES, hash_hex);
    strcpy(out, "{\"reply_id\":\"");
    strcat(out, reply_hex);
    strcat(out, "\",\"expected_hash\":\"");
    strcat(out, hash_hex);
    strcat(out, "\",\"revision\":");
    strcat(out, rev);
    strcat(out, "}");
}

static void inbox_ask_reply_ref_format_withdraw(const uint8_t reply_id[MAIL_ID_BYTES], char *out) {
    char reply_hex[33];
    inbox_ask_bench_hex(reply_id, MAIL_ID_BYTES, reply_hex);
    strcpy(out, "{\"reply_id\":\"");
    strcat(out, reply_hex);
    strcat(out, "\"}");
}

static void inbox_ask_reply_ref_format_resolve(const uint8_t reply_id[MAIL_ID_BYTES], const char *resolution,
                                               char *out) {
    char reply_hex[33];
    inbox_ask_bench_hex(reply_id, MAIL_ID_BYTES, reply_hex);
    strcpy(out, "{\"reply_id\":\"");
    strcat(out, reply_hex);
    strcat(out, "\",\"resolution\":\"");
    strcat(out, resolution);
    strcat(out, "\"}");
}

static bool inbox_ask_reply_ref_draft(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_byte,
                                      uint8_t hash_byte, uint8_t reply_id[MAIL_ID_BYTES]) {
    if (!inbox_ask_reply_ref_reply_id(thread_id, nonce_byte, reply_id)) return false;
    inbox_ask_reply_ref_format_draft(thread_id, nonce_byte, hash_byte, inbox_ask_reply_ref_args);
    return inbox_ask_bench_call(1, 1, 4, inbox_ask_reply_ref_args);
}

static bool inbox_ask_reply_ref_rewrite(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t hash_byte) {
    inbox_ask_reply_ref_format_rewrite(reply_id, hash_byte, inbox_ask_reply_ref_args);
    return inbox_ask_bench_call(1, 1, 6, inbox_ask_reply_ref_args);
}

static bool inbox_ask_reply_ref_approve(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t hash_byte,
                                        const char *rev) {
    inbox_ask_reply_ref_format_approve(reply_id, hash_byte, rev, inbox_ask_reply_ref_args);
    return inbox_ask_bench_call(1, 1, 7, inbox_ask_reply_ref_args);
}

static bool inbox_ask_reply_ref_withdraw(const uint8_t reply_id[MAIL_ID_BYTES]) {
    inbox_ask_reply_ref_format_withdraw(reply_id, inbox_ask_reply_ref_args);
    return inbox_ask_bench_call(1, 1, 8, inbox_ask_reply_ref_args);
}

static bool inbox_ask_reply_ref_resolve(const uint8_t reply_id[MAIL_ID_BYTES], const char *resolution) {
    inbox_ask_reply_ref_format_resolve(reply_id, resolution, inbox_ask_reply_ref_args);
    return inbox_ask_bench_call(1, 1, 9, inbox_ask_reply_ref_args);
}

static bool inbox_ask_reply_ref_make_unknown(uint8_t reply_id[MAIL_ID_BYTES]) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_reply_unknown unknown = {.unknown_utc = 1769940000, .reason = 3};
    if (!inbox_ask_reply_ref_seed_thread(thread_id)) return false;
    if (!inbox_ask_reply_ref_draft(thread_id, 0x56, 0xee, reply_id)) return false;
    if (!inbox_ask_reply_ref_approve(reply_id, 0xee, "1")) return false;
    memcpy(unknown.reply_id, reply_id, MAIL_ID_BYTES);
    return inbox_ask_bench_step(&inbox_ask_reply_ref_b, MAIL_REPLY_UNKNOWN, &unknown, sizeof unknown);
}

static bool inbox_ask_reply_ref_fill_open(const uint8_t thread_id[MAIL_ID_BYTES]) {
    const mail_reply_thread_slot *thread =
        mail_replies_find_thread(inbox_ask_bench_replies(&inbox_ask_reply_ref_b), thread_id);
    if (thread == NULL) return false;
    for (uint32_t index = 0; index < 256U; index++) {
        mail_reply_drafted fact;
        memset(&fact, 0, sizeof fact);
        memset(fact.reply_id, 0x33, sizeof fact.reply_id);
        fact.reply_id[0] = (uint8_t)(index + 1U);
        memcpy(fact.thread_id, thread_id, MAIL_ID_BYTES);
        memcpy(fact.recipient_mark_hash, thread->recipient_mark_hash, MAIL_HASH_BYTES);
        memset(fact.text_hash, 0x44, sizeof fact.text_hash);
        fact.created_utc = (int64_t)1769940000 + (int64_t)index;
        fact.text_bytes = 40U;
        fact.person = 1U;
        fact.channel = 1U;
        fact.author_kind = MAIL_AUTHOR_PERSON;
        if (!inbox_ask_bench_fold_stored(&inbox_ask_reply_ref_b, MAIL_REPLY_DRAFTED, &fact, sizeof fact)) {
            return false;
        }
    }
    return true;
}

static void inbox_ask_reply_ref_sweep_reply(const uint8_t reply_id[MAIL_ID_BYTES]) {
    mail_message_removed removed;
    memset(&removed, 0, sizeof removed);
    memcpy(removed.message_id, reply_id, MAIL_ID_BYTES);
    memset(removed.blob_hash, 0x77, sizeof removed.blob_hash);
    removed.removed_utc = 1769940000;
    removed.channel = 1;
    removed.reason = 1;
    (void)inbox_ask_bench_fold_stored(&inbox_ask_reply_ref_b, MAIL_MESSAGE_REMOVED, &removed, sizeof removed);
}

static void t_inbox_ask_refuses_reply_not_found(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 2};
    uint8_t missing_reply[MAIL_ID_BYTES];
    uint32_t before;
    memset(missing_reply, 0x77, sizeof missing_reply);
    CHECK(test, inbox_ask_reply_ref_seed_owner());
    inbox_ask_reply_ref_format_withdraw(missing_reply, inbox_ask_reply_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 8, inbox_ask_reply_ref_args));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_reply_on_erased_thread(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 3, .audit = 3, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_thread_erased erased;
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    memset(&erased, 0, sizeof erased);
    memcpy(erased.thread_id, thread_id, MAIL_ID_BYTES);
    erased.erased_utc = 1769940000;
    erased.person = 1;
    CHECK(test, inbox_ask_bench_step(&inbox_ask_reply_ref_b, MAIL_THREAD_ERASED, &erased, sizeof erased));
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_withdraw(reply_id));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static bool inbox_ask_reply_ref_fold_unmarked_thread(const uint8_t thread_id[MAIL_ID_BYTES],
                                                      const uint8_t message_id[MAIL_ID_BYTES]) {
    mail_thread_opened opened;
    mail_message_received received;
    memset(&opened, 0, sizeof opened);
    memcpy(opened.thread_id, thread_id, MAIL_ID_BYTES);
    opened.opened_utc = 1769940000;
    opened.channel = 1;
    if (!inbox_ask_bench_fold_stored(&inbox_ask_reply_ref_b, MAIL_THREAD_OPENED, &opened, sizeof opened)) {
        return false;
    }
    memset(&received, 0, sizeof received);
    memcpy(received.message_id, message_id, MAIL_ID_BYTES);
    memcpy(received.thread_id, thread_id, MAIL_ID_BYTES);
    memset(received.text_hash, 0x66, sizeof received.text_hash);
    received.received_utc = 1769940000;
    received.text_bytes = 32;
    received.channel = 1;
    return inbox_ask_bench_fold_stored(&inbox_ask_reply_ref_b, MAIL_MESSAGE_RECEIVED, &received, sizeof received);
}

static void t_inbox_ask_refuses_draft_thread_unknown(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 3};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t message_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    memset(thread_id, 0x44, sizeof thread_id);
    memset(message_id, 0x55, sizeof message_id);
    CHECK(test, inbox_ask_reply_ref_seed_owner());
    CHECK(test, inbox_ask_reply_ref_fold_unmarked_thread(thread_id, message_id));
    CHECK(test, inbox_ask_reply_ref_reply_id(thread_id, 0x12, reply_id));
    inbox_ask_reply_ref_format_draft(thread_id, 0x12, 0xaa, inbox_ask_reply_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_reply_ref_args));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_draft_duplicate_unchanged(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 5, .audit = 1, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    inbox_ask_reply_ref_format_draft(thread_id, 0x12, 0xaa, inbox_ask_reply_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_reply_ref_args));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_draft_full(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 1};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_reply_ref_fill_open(thread_id));
    CHECK(test, inbox_ask_reply_ref_reply_id(thread_id, 0x12, reply_id));
    inbox_ask_reply_ref_format_draft(thread_id, 0x12, 0xaa, inbox_ask_reply_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_reply_ref_args));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_rewrite_swept_reply(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 9};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    inbox_ask_reply_ref_sweep_reply(reply_id);
    CHECK_EQ_U64(test, mail_replies_find(inbox_ask_bench_replies(&inbox_ask_reply_ref_b), reply_id)->swept, 1);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_rewrite(reply_id, 0xbb));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_rewrite_unknown_reply(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 14};
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_make_unknown(reply_id));
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_rewrite(reply_id, 0xbb));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_rewrite_sent_reply(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 9};
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_make_unknown(reply_id));
    CHECK(test, inbox_ask_reply_ref_resolve(reply_id, "sent"));
    CHECK_EQ_U64(test, mail_replies_find(inbox_ask_bench_replies(&inbox_ask_reply_ref_b), reply_id)->state, 4);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_rewrite(reply_id, 0xbb));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_rewrite_revision_exhausted(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 4};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_revised revised;
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    memset(&revised, 0, sizeof revised);
    memcpy(revised.reply_id, reply_id, MAIL_ID_BYTES);
    memset(revised.text_hash, 0xdd, sizeof revised.text_hash);
    revised.changed_utc = 1769940001;
    revised.revision = UINT32_MAX;
    revised.text_bytes = 42;
    revised.person = 1;
    revised.author_kind = MAIL_AUTHOR_PERSON;
    CHECK(test, inbox_ask_bench_fold_stored(&inbox_ask_reply_ref_b, MAIL_REPLY_REWRITTEN, &revised,
                                            sizeof revised));
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_rewrite(reply_id, 0xbb));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_rewrite_same_hash(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 11};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_rewrite(reply_id, 0xaa));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_approve_swept_reply(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 9};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    inbox_ask_reply_ref_sweep_reply(reply_id);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_approve(reply_id, 0xaa, "1"));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_approve_unknown_reply(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 14};
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_make_unknown(reply_id));
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_approve(reply_id, 0xee, "1"));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_approve_bad_transition(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 9};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    CHECK(test, inbox_ask_reply_ref_approve(reply_id, 0xaa, "1"));
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_approve(reply_id, 0xaa, "1"));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_approve_revision_mismatch(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 10};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_approve(reply_id, 0xaa, "2"));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_approve_in_flight(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 13};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t first_reply[MAIL_ID_BYTES];
    uint8_t second_reply[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x12, 0xaa, first_reply));
    CHECK(test, inbox_ask_reply_ref_approve(first_reply, 0xaa, "1"));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x13, 0xbb, second_reply));
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_approve(second_reply, 0xbb, "1"));
    inbox_ask_reply_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_approve_record_window_closed(ctest_t *test) {
    static const inbox_ask_reply_ref_want want = {.outcome = 4, .audit = 4, .reason = 17};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_receive_window window;
    mail_inbox_answered answered;
    uint32_t before;
    CHECK(test, inbox_ask_reply_ref_seed_thread(thread_id));
    memset(&window, 0, sizeof window);
    memset(window.ext_id_hash, 0x51, sizeof window.ext_id_hash);
    window.window_closes_utc = (int64_t)1769940000 + 10;
    window.channel = 1;
    CHECK(test, inbox_ask_bench_fold_stored(&inbox_ask_reply_ref_b, MAIL_RECEIVE_WINDOW, &window, sizeof window));
    CHECK(test, inbox_ask_reply_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    inbox_ask_reply_ref_b.time_us = (int64_t)(1769940010) * 1000000LL;
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_reply_ref_approve(reply_id, 0xaa, "1"));
    inbox_ask_reply_ref_expect(test, &want, before);
    CHECK(test, inbox_ask_bench_last_answered(&answered));
    CHECK_EQ_I64(test, answered.detail_utc, (int64_t)1769940010);
}

CTEST_SUITE("inbox_ask_reply_refusals",
            {"inbox_ask_refuses_reply_not_found", t_inbox_ask_refuses_reply_not_found},
            {"inbox_ask_refuses_reply_on_erased_thread", t_inbox_ask_refuses_reply_on_erased_thread},
            {"inbox_ask_refuses_draft_thread_unknown", t_inbox_ask_refuses_draft_thread_unknown},
            {"inbox_ask_refuses_draft_duplicate_unchanged", t_inbox_ask_refuses_draft_duplicate_unchanged},
            {"inbox_ask_refuses_draft_full", t_inbox_ask_refuses_draft_full},
            {"inbox_ask_refuses_rewrite_swept_reply", t_inbox_ask_refuses_rewrite_swept_reply},
            {"inbox_ask_refuses_rewrite_unknown_reply", t_inbox_ask_refuses_rewrite_unknown_reply},
            {"inbox_ask_refuses_rewrite_sent_reply", t_inbox_ask_refuses_rewrite_sent_reply},
            {"inbox_ask_refuses_rewrite_revision_exhausted", t_inbox_ask_refuses_rewrite_revision_exhausted},
            {"inbox_ask_refuses_rewrite_same_hash", t_inbox_ask_refuses_rewrite_same_hash},
            {"inbox_ask_refuses_approve_swept_reply", t_inbox_ask_refuses_approve_swept_reply},
            {"inbox_ask_refuses_approve_unknown_reply", t_inbox_ask_refuses_approve_unknown_reply},
            {"inbox_ask_refuses_approve_bad_transition", t_inbox_ask_refuses_approve_bad_transition},
            {"inbox_ask_refuses_approve_revision_mismatch", t_inbox_ask_refuses_approve_revision_mismatch},
            {"inbox_ask_refuses_approve_in_flight", t_inbox_ask_refuses_approve_in_flight},
            {"inbox_ask_refuses_approve_record_window_closed", t_inbox_ask_refuses_approve_record_window_closed}
)
