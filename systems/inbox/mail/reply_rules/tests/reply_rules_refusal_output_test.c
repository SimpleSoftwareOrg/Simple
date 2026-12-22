#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/reply_rules/reply_rules.h"

static void reply_rules_refusal_output_guard_unchanged(ctest_t *test, const uint8_t *guarded) {
    for (size_t index = 0; index < 32; index++) {
        CHECK_EQ_U64(test, guarded[index], 0xA5);
    }
}

static void reply_rules_refusal_output_guard_edges(ctest_t *test, const uint8_t *guarded) {
    for (size_t index = 0; index < 8; index++) {
        CHECK_EQ_U64(test, guarded[index], 0xA5);
        CHECK_EQ_U64(test, guarded[index + 24], 0xA5);
    }
}

static void t_reply_rules_refusal_derive_id_null_thread_id_refused(ctest_t *test) {
    uint8_t guarded[32];
    uint8_t nonce[16];
    memset(guarded, 0xA5, sizeof guarded);
    memset(nonce, 0x33, sizeof nonce);
    CHECK(test, !mail_replies_derive_id(NULL, nonce, guarded + 8));
    reply_rules_refusal_output_guard_unchanged(test, guarded);
}

static void t_reply_rules_refusal_derive_id_null_nonce_refused(ctest_t *test) {
    uint8_t guarded[32];
    uint8_t thread_id[16];
    memset(guarded, 0xA5, sizeof guarded);
    memset(thread_id, 0x22, sizeof thread_id);
    CHECK(test, !mail_replies_derive_id(thread_id, NULL, guarded + 8));
    reply_rules_refusal_output_guard_unchanged(test, guarded);
}

static void t_reply_rules_refusal_derive_id_null_output_refused(ctest_t *test) {
    uint8_t thread_id[16];
    uint8_t nonce[16];
    memset(thread_id, 0x22, sizeof thread_id);
    memset(nonce, 0x33, sizeof nonce);
    CHECK(test, !mail_replies_derive_id(thread_id, nonce, NULL));
}

static void t_reply_rules_refusal_derive_msg_id_null_ext_hash_refused(ctest_t *test) {
    uint8_t guarded[32];
    uint8_t thread_hash[32];
    memset(guarded, 0xA5, sizeof guarded);
    memset(thread_hash, 0x44, sizeof thread_hash);
    CHECK(test, !mail_reply_derive_msg_id(5, NULL, thread_hash, guarded + 8));
    reply_rules_refusal_output_guard_unchanged(test, guarded);
}

static void t_reply_rules_refusal_derive_msg_id_null_thread_hash_refused(ctest_t *test) {
    uint8_t guarded[32];
    uint8_t ext_hash[32];
    memset(guarded, 0xA5, sizeof guarded);
    memset(ext_hash, 0x55, sizeof ext_hash);
    CHECK(test, !mail_reply_derive_msg_id(5, ext_hash, NULL, guarded + 8));
    reply_rules_refusal_output_guard_unchanged(test, guarded);
}

static void t_reply_rules_refusal_derive_msg_id_null_output_refused(ctest_t *test) {
    uint8_t ext_hash[32];
    uint8_t thread_hash[32];
    memset(ext_hash, 0x55, sizeof ext_hash);
    memset(thread_hash, 0x44, sizeof thread_hash);
    CHECK(test, !mail_reply_derive_msg_id(5, ext_hash, thread_hash, NULL));
}

static void t_reply_rules_refusal_derive_thread_id_null_thread_hash_refused(ctest_t *test) {
    uint8_t guarded[32];
    memset(guarded, 0xA5, sizeof guarded);
    CHECK(test, !mail_reply_derive_thread_id(7, NULL, guarded + 8));
    reply_rules_refusal_output_guard_unchanged(test, guarded);
}

static void t_reply_rules_refusal_derive_thread_id_null_output_refused(ctest_t *test) {
    uint8_t thread_hash[32];
    memset(thread_hash, 0x66, sizeof thread_hash);
    CHECK(test, !mail_reply_derive_thread_id(7, thread_hash, NULL));
}

static void t_reply_rules_refusal_derive_id_sha256_failure_unreachable(ctest_t *test) {
    uint8_t guarded[32];
    uint8_t thread_id[16];
    uint8_t nonce[16];
    memset(guarded, 0xA5, sizeof guarded);
    memset(thread_id, 0x22, sizeof thread_id);
    memset(nonce, 0x33, sizeof nonce);
    CHECK(test, mail_replies_derive_id(thread_id, nonce, guarded + 8));
    reply_rules_refusal_output_guard_edges(test, guarded);
}

static void t_reply_rules_refusal_derive_msg_id_sha256_failure_unreachable(ctest_t *test) {
    uint8_t guarded[32];
    uint8_t ext_hash[32];
    uint8_t thread_hash[32];
    memset(guarded, 0xA5, sizeof guarded);
    memset(ext_hash, 0x55, sizeof ext_hash);
    memset(thread_hash, 0x44, sizeof thread_hash);
    CHECK(test, mail_reply_derive_msg_id(5, ext_hash, thread_hash, guarded + 8));
    reply_rules_refusal_output_guard_edges(test, guarded);
}

static void t_reply_rules_refusal_derive_thread_id_sha256_failure_unreachable(ctest_t *test) {
    uint8_t guarded[32];
    uint8_t thread_hash[32];
    memset(guarded, 0xA5, sizeof guarded);
    memset(thread_hash, 0x66, sizeof thread_hash);
    CHECK(test, mail_reply_derive_thread_id(7, thread_hash, guarded + 8));
    reply_rules_refusal_output_guard_edges(test, guarded);
}

CTEST_SUITE("reply_rules_refusal_output",
            {"derive_id_null_thread_id_refused", t_reply_rules_refusal_derive_id_null_thread_id_refused},
            {"derive_id_null_nonce_refused", t_reply_rules_refusal_derive_id_null_nonce_refused},
            {"derive_id_null_output_refused", t_reply_rules_refusal_derive_id_null_output_refused},
            {"derive_msg_id_null_ext_hash_refused",
             t_reply_rules_refusal_derive_msg_id_null_ext_hash_refused},
            {"derive_msg_id_null_thread_hash_refused",
             t_reply_rules_refusal_derive_msg_id_null_thread_hash_refused},
            {"derive_msg_id_null_output_refused", t_reply_rules_refusal_derive_msg_id_null_output_refused},
            {"derive_thread_id_null_thread_hash_refused",
             t_reply_rules_refusal_derive_thread_id_null_thread_hash_refused},
            {"derive_thread_id_null_output_refused",
             t_reply_rules_refusal_derive_thread_id_null_output_refused},
            {"derive_id_sha256_failure_unreachable",
             t_reply_rules_refusal_derive_id_sha256_failure_unreachable},
            {"derive_msg_id_sha256_failure_unreachable",
             t_reply_rules_refusal_derive_msg_id_sha256_failure_unreachable},
            {"derive_thread_id_sha256_failure_unreachable",
             t_reply_rules_refusal_derive_thread_id_sha256_failure_unreachable})
