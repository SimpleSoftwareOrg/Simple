#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_ask/tests/inbox_ask_bench.h"

static inbox_ask_bench inbox_ask_resolve_ref_b;
static char inbox_ask_resolve_ref_args[512];

typedef struct inbox_ask_resolve_ref_want {
    uint8_t outcome;
    uint8_t audit;
    uint8_t reason;
    uint8_t reserved;
} inbox_ask_resolve_ref_want;

static bool inbox_ask_resolve_ref_seed_owner(void) {
    if (!inbox_ask_bench_open(&inbox_ask_resolve_ref_b)) return false;
    if (!inbox_ask_bench_seed_owner(&inbox_ask_resolve_ref_b, "owner-fake@example.invalid")) return false;
    if (!inbox_ask_bench_add_person(&inbox_ask_resolve_ref_b, 1, "Owner", "owner-fake@example.invalid")) return false;
    return inbox_ask_bench_add_person(&inbox_ask_resolve_ref_b, 3, "Resp", "resp-fake@example.invalid");
}

static bool inbox_ask_resolve_ref_seed_thread(uint8_t thread_id[MAIL_ID_BYTES]) {
    if (!inbox_ask_resolve_ref_seed_owner()) return false;
    if (!inbox_ask_bench_receive(&inbox_ask_resolve_ref_b, 1, 0x51, thread_id)) return false;
    return inbox_ask_bench_grant(&inbox_ask_resolve_ref_b, 3, thread_id, 1);
}

static void inbox_ask_resolve_ref_expect(ctest_t *test, const inbox_ask_resolve_ref_want *want,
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

static bool inbox_ask_resolve_ref_reply_id(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_byte,
                                           uint8_t reply_id[MAIL_ID_BYTES]) {
    uint8_t nonce[MAIL_ID_BYTES];
    memset(nonce, nonce_byte, sizeof nonce);
    return mail_replies_derive_id(thread_id, nonce, reply_id);
}

static void inbox_ask_resolve_ref_format_draft(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_byte,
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

static void inbox_ask_resolve_ref_format_approve(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t hash_byte,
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

static void inbox_ask_resolve_ref_format_withdraw(const uint8_t reply_id[MAIL_ID_BYTES], char *out) {
    char reply_hex[33];
    inbox_ask_bench_hex(reply_id, MAIL_ID_BYTES, reply_hex);
    strcpy(out, "{\"reply_id\":\"");
    strcat(out, reply_hex);
    strcat(out, "\"}");
}

static void inbox_ask_resolve_ref_format_resolve(const uint8_t reply_id[MAIL_ID_BYTES], const char *resolution,
                                                 char *out) {
    char reply_hex[33];
    inbox_ask_bench_hex(reply_id, MAIL_ID_BYTES, reply_hex);
    strcpy(out, "{\"reply_id\":\"");
    strcat(out, reply_hex);
    strcat(out, "\",\"resolution\":\"");
    strcat(out, resolution);
    strcat(out, "\"}");
}

static bool inbox_ask_resolve_ref_draft(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_byte,
                                        uint8_t hash_byte, uint8_t reply_id[MAIL_ID_BYTES]) {
    if (!inbox_ask_resolve_ref_reply_id(thread_id, nonce_byte, reply_id)) return false;
    inbox_ask_resolve_ref_format_draft(thread_id, nonce_byte, hash_byte, inbox_ask_resolve_ref_args);
    return inbox_ask_bench_call(1, 1, 4, inbox_ask_resolve_ref_args);
}

static bool inbox_ask_resolve_ref_approve(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t hash_byte,
                                          const char *rev) {
    inbox_ask_resolve_ref_format_approve(reply_id, hash_byte, rev, inbox_ask_resolve_ref_args);
    return inbox_ask_bench_call(1, 1, 7, inbox_ask_resolve_ref_args);
}

static bool inbox_ask_resolve_ref_withdraw(const uint8_t reply_id[MAIL_ID_BYTES]) {
    inbox_ask_resolve_ref_format_withdraw(reply_id, inbox_ask_resolve_ref_args);
    return inbox_ask_bench_call(1, 1, 8, inbox_ask_resolve_ref_args);
}

static bool inbox_ask_resolve_ref_resolve(const uint8_t reply_id[MAIL_ID_BYTES], const char *resolution) {
    inbox_ask_resolve_ref_format_resolve(reply_id, resolution, inbox_ask_resolve_ref_args);
    return inbox_ask_bench_call(1, 1, 9, inbox_ask_resolve_ref_args);
}

static void t_inbox_ask_refuses_approve_disclosure_mismatch_unreachable(ctest_t *test) {
    static const inbox_ask_resolve_ref_want want = {.outcome = 4, .audit = 4, .reason = 2};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_drafted fact;
    const mail_reply_thread_slot *thread;
    uint32_t before;
    CHECK(test, inbox_ask_resolve_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_resolve_ref_reply_id(thread_id, 0x12, reply_id));
    thread = mail_replies_find_thread(inbox_ask_bench_replies(&inbox_ask_resolve_ref_b), thread_id);
    CHECK(test, thread != NULL);
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(fact.thread_id, thread_id, MAIL_ID_BYTES);
    memcpy(fact.recipient_mark_hash, thread->recipient_mark_hash, MAIL_HASH_BYTES);
    memset(fact.text_hash, 0xaa, sizeof fact.text_hash);
    fact.text_bytes = 40;
    fact.channel = 1;
    fact.author_kind = MAIL_AUTHOR_MODEL;
    CHECK(test, inbox_ask_bench_fold_stored(&inbox_ask_resolve_ref_b, MAIL_REPLY_DRAFTED, &fact, sizeof fact));
    CHECK(test, mail_replies_find(inbox_ask_bench_replies(&inbox_ask_resolve_ref_b), reply_id) == NULL);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_resolve_ref_approve(reply_id, 0xaa, "1"));
    inbox_ask_resolve_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_approve_thread_unknown_unreachable(ctest_t *test) {
    static const inbox_ask_resolve_ref_want want = {.outcome = 4, .audit = 4, .reason = 2};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t missing_thread[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_reply_drafted fact;
    uint32_t before;
    memset(missing_thread, 0x88, sizeof missing_thread);
    CHECK(test, inbox_ask_resolve_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_resolve_ref_reply_id(thread_id, 0x12, reply_id));
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(fact.thread_id, missing_thread, MAIL_ID_BYTES);
    memset(fact.text_hash, 0xaa, sizeof fact.text_hash);
    fact.text_bytes = 40;
    fact.person = 1;
    fact.channel = 1;
    fact.author_kind = MAIL_AUTHOR_PERSON;
    CHECK(test, inbox_ask_bench_fold_stored(&inbox_ask_resolve_ref_b, MAIL_REPLY_DRAFTED, &fact, sizeof fact));
    CHECK(test, mail_replies_find(inbox_ask_bench_replies(&inbox_ask_resolve_ref_b), reply_id) == NULL);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_resolve_ref_approve(reply_id, 0xaa, "1"));
    inbox_ask_resolve_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_withdraw_bad_transition(ctest_t *test) {
    static const inbox_ask_resolve_ref_want want = {.outcome = 4, .audit = 4, .reason = 9};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_resolve_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_resolve_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    CHECK(test, inbox_ask_resolve_ref_withdraw(reply_id));
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_resolve_ref_withdraw(reply_id));
    inbox_ask_resolve_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_resolve_bad_transition(ctest_t *test) {
    static const inbox_ask_resolve_ref_want want = {.outcome = 4, .audit = 4, .reason = 9};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_resolve_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_resolve_ref_draft(thread_id, 0x12, 0xaa, reply_id));
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_resolve_ref_resolve(reply_id, "not_sent"));
    inbox_ask_resolve_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_resolve_missing_resolution(ctest_t *test) {
    static const inbox_ask_resolve_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t missing_reply[MAIL_ID_BYTES];
    uint32_t before;
    memset(missing_reply, 0x77, sizeof missing_reply);
    CHECK(test, inbox_ask_resolve_ref_seed_owner());
    inbox_ask_resolve_ref_format_withdraw(missing_reply, inbox_ask_resolve_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 9, inbox_ask_resolve_ref_args));
    inbox_ask_resolve_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_resolve_unknown_word(ctest_t *test) {
    static const inbox_ask_resolve_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t missing_reply[MAIL_ID_BYTES];
    uint32_t before;
    memset(missing_reply, 0x77, sizeof missing_reply);
    CHECK(test, inbox_ask_resolve_ref_seed_owner());
    inbox_ask_resolve_ref_format_resolve(missing_reply, "maybe", inbox_ask_resolve_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 9, inbox_ask_resolve_ref_args));
    inbox_ask_resolve_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_approve_revision_invalid(ctest_t *test) {
    static const inbox_ask_resolve_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t missing_reply[MAIL_ID_BYTES];
    uint32_t before;
    memset(missing_reply, 0x77, sizeof missing_reply);
    CHECK(test, inbox_ask_resolve_ref_seed_owner());
    inbox_ask_resolve_ref_format_approve(missing_reply, 0xaa, "0", inbox_ask_resolve_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 7, inbox_ask_resolve_ref_args));
    inbox_ask_resolve_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_rewrite_missing_reply_id(ctest_t *test) {
    static const inbox_ask_resolve_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_resolve_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 6, "{\"text_blob\":{}}"));
    inbox_ask_resolve_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_withdraw_missing_reply_id(ctest_t *test) {
    static const inbox_ask_resolve_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_resolve_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 8, "{}"));
    inbox_ask_resolve_ref_expect(test, &want, before);
}

CTEST_SUITE("inbox_ask_resolve_refusals",
            {"inbox_ask_refuses_approve_disclosure_mismatch_unreachable",
             t_inbox_ask_refuses_approve_disclosure_mismatch_unreachable},
            {"inbox_ask_refuses_approve_thread_unknown_unreachable",
             t_inbox_ask_refuses_approve_thread_unknown_unreachable},
            {"inbox_ask_refuses_withdraw_bad_transition", t_inbox_ask_refuses_withdraw_bad_transition},
            {"inbox_ask_refuses_resolve_bad_transition", t_inbox_ask_refuses_resolve_bad_transition},
            {"inbox_ask_refuses_resolve_missing_resolution", t_inbox_ask_refuses_resolve_missing_resolution},
            {"inbox_ask_refuses_resolve_unknown_word", t_inbox_ask_refuses_resolve_unknown_word},
            {"inbox_ask_refuses_approve_revision_invalid", t_inbox_ask_refuses_approve_revision_invalid},
            {"inbox_ask_refuses_rewrite_missing_reply_id", t_inbox_ask_refuses_rewrite_missing_reply_id},
            {"inbox_ask_refuses_withdraw_missing_reply_id", t_inbox_ask_refuses_withdraw_missing_reply_id})
