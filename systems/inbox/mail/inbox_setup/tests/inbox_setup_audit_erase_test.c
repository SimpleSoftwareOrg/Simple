#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_setup/tests/inbox_setup_bench.h"

static inbox_setup_bench inbox_setup_audit_erase_bench;
static char inbox_setup_audit_erase_reply[512];
static char inbox_setup_audit_erase_args[256];
static char inbox_setup_audit_erase_hex[33];

typedef struct inbox_setup_audit_erase_spec {
    uint16_t tool;
    uint8_t outcome;
    uint8_t reserved;
    const char *args_json;
    const char *want_text;
} inbox_setup_audit_erase_spec;

static bool inbox_setup_audit_erase_seed(void) {
    if (!inbox_setup_bench_open(&inbox_setup_audit_erase_bench)) return false;
    if (!inbox_setup_bench_seed_owner(&inbox_setup_audit_erase_bench, "owner-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&inbox_setup_audit_erase_bench, 1, "Owner One",
                                      "owner-fake@example.invalid")) return false;
    return inbox_setup_bench_add_person(&inbox_setup_audit_erase_bench, 2, "Staff Two",
                                        "staff-fake@example.invalid");
}

static bool inbox_setup_audit_erase_call(const char *args) {
    inbox_setup_call_spec call = {.caller = 1, .person = 1, .tool = 16, .args_json = args};
    return inbox_setup_bench_call(&inbox_setup_audit_erase_bench, &call);
}

static bool inbox_setup_audit_erase_receive(uint8_t msg_tag, uint8_t thread_tag, uint8_t *out_thread) {
    inbox_setup_msg_spec spec = {.channel = 1, .msg_tag = msg_tag, .thread_tag = thread_tag,
                                 .out_thread = out_thread};
    return inbox_setup_bench_receive(&inbox_setup_audit_erase_bench, &spec);
}

static void inbox_setup_audit_erase_check(ctest_t *test, const inbox_setup_audit_erase_spec *expected) {
    call_reply fixed;
    mail_setup_viewed viewed;
    uint64_t before = inbox_setup_audit_state_digest();
    CHECK(test, inbox_setup_audit_erase_call(expected->args_json));
    CHECK(test, inbox_setup_bench_last_reply(&fixed, inbox_setup_audit_erase_reply,
                                             sizeof inbox_setup_audit_erase_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, inbox_setup_audit_erase_reply, expected->want_text);
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 2);
    CHECK(test, inbox_setup_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, expected->outcome);
    CHECK_EQ_U64(test, viewed.action, 6);
    CHECK_EQ_U64(test, viewed.person, 1);
    CHECK_EQ_U64(test, viewed.caller, 1);
    CHECK_EQ_U64(test, inbox_setup_bench_access_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_removed_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), before);
}

static void inbox_setup_audit_erase_expect_invalid(ctest_t *test, const char *args, const char *want) {
    inbox_setup_audit_erase_spec expected = {.tool = 16, .outcome = MAIL_INBOX_AUDIT_INVALID,
        .args_json = args, .want_text = want};
    inbox_setup_audit_erase_check(test, &expected);
}

static void inbox_setup_audit_erase_expect_notfound(ctest_t *test, const char *args) {
    inbox_setup_audit_erase_spec expected = {.tool = 16, .outcome = MAIL_INBOX_AUDIT_NOT_FOUND,
        .args_json = args, .want_text = "Not found: no such thread.\n"};
    inbox_setup_audit_erase_check(test, &expected);
}

static void inbox_setup_audit_erase_expect_ok(ctest_t *test, const char *args, const char *want,
                                              uint16_t swept) {
    call_reply fixed;
    mail_setup_viewed viewed;
    CHECK(test, inbox_setup_audit_erase_call(args));
    CHECK(test, inbox_setup_bench_last_reply(&fixed, inbox_setup_audit_erase_reply,
                                             sizeof inbox_setup_audit_erase_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_STR(test, inbox_setup_audit_erase_reply, want);
    CHECK(test, inbox_setup_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, MAIL_INBOX_AUDIT_ALLOWED);
    CHECK_EQ_U64(test, viewed.action, 6);
    CHECK_EQ_U64(test, viewed.person, 1);
    CHECK_EQ_U64(test, viewed.caller, 1);
    CHECK_EQ_U64(test, viewed.items, swept);
}

static void inbox_setup_audit_erase_make_confirm(const char *hex, char *out) {
    snprintf(out, 256, "{\"thread_id\":\"%s\",\"confirm\":\"erase thread %s\"}", hex, hex);
}

static void inbox_setup_audit_t_erase_missing_thread_id_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_erase_seed());
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"confirm\":\"erase thread 11111111111111111111111111111111\"}",
        "Refused: invalid thread_id.\n");
}

static void inbox_setup_audit_t_erase_missing_confirm_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_erase_seed());
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"11111111111111111111111111111111\"}",
        "Refused: confirm must match 'erase thread <thread_id>'.\n");
}

static void inbox_setup_audit_t_erase_thread_id_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_erase_seed());
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":7,\"confirm\":\"erase thread 11111111111111111111111111111111\"}",
        "Refused: invalid thread_id.\n");
}

static void inbox_setup_audit_t_erase_confirm_wrong_type_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_erase_seed());
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"11111111111111111111111111111111\",\"confirm\":7}",
        "Refused: confirm must match 'erase thread <thread_id>'.\n");
}

static void inbox_setup_audit_t_erase_thread_id_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_erase_seed());
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"11111111111111111111111111111111\","
        "\"thread_id\":\"22222222222222222222222222222222\","
        "\"confirm\":\"erase thread 11111111111111111111111111111111\"}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_erase_confirm_duplicate_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_erase_seed());
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"11111111111111111111111111111111\","
        "\"confirm\":\"erase thread 11111111111111111111111111111111\","
        "\"confirm\":\"erase thread 11111111111111111111111111111111\"}",
        "Invalid: malformed JSON arguments.\n");
}

static void inbox_setup_audit_t_erase_thread_id_invalid_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_erase_seed());
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"00000000000000000000000000000000\","
        "\"confirm\":\"erase thread 00000000000000000000000000000000\"}",
        "Refused: invalid thread_id.\n");
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\","
        "\"confirm\":\"erase thread AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}",
        "Refused: invalid thread_id.\n");
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"11\",\"confirm\":\"erase thread 11\"}",
        "Refused: invalid thread_id.\n");
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"gggggggggggggggggggggggggggggggg\","
        "\"confirm\":\"erase thread gggggggggggggggggggggggggggggggg\"}",
        "Refused: invalid thread_id.\n");
}

static void inbox_setup_audit_t_erase_confirm_case_mismatch_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_erase_seed());
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"confirm\":\"erase thread AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"}",
        "Refused: confirm must match 'erase thread <thread_id>'.\n");
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"confirm\":\"Erase thread aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
        "Refused: confirm must match 'erase thread <thread_id>'.\n");
}

static void inbox_setup_audit_t_erase_confirm_one_digit_mismatch_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_erase_seed());
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"confirm\":\"erase thread aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaab\"}",
        "Refused: confirm must match 'erase thread <thread_id>'.\n");
}

static void inbox_setup_audit_t_erase_confirm_trailing_space_refused(ctest_t *test) {
    CHECK(test, inbox_setup_audit_erase_seed());
    inbox_setup_audit_erase_expect_invalid(test,
        "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"confirm\":\"erase thread aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa \"}",
        "Refused: confirm must match 'erase thread <thread_id>'.\n");
}

static void inbox_setup_audit_t_erase_confirm_other_thread_refused(ctest_t *test) {
    uint8_t first_id[MAIL_ID_BYTES];
    uint8_t second_id[MAIL_ID_BYTES];
    char first_hex[33];
    char second_hex[33];
    CHECK(test, inbox_setup_audit_erase_seed());
    CHECK(test, inbox_setup_audit_erase_receive(0x11, 0x21, first_id));
    CHECK(test, inbox_setup_audit_erase_receive(0x12, 0x22, second_id));
    inbox_setup_bench_hex(first_id, MAIL_ID_BYTES, first_hex);
    inbox_setup_bench_hex(second_id, MAIL_ID_BYTES, second_hex);
    snprintf(inbox_setup_audit_erase_args, sizeof inbox_setup_audit_erase_args,
             "{\"thread_id\":\"%s\",\"confirm\":\"erase thread %s\"}", first_hex, second_hex);
    inbox_setup_audit_erase_expect_invalid(test, inbox_setup_audit_erase_args,
        "Refused: confirm must match 'erase thread <thread_id>'.\n");
    CHECK(test, !inbox_view_thread_erased(inbox_setup_bench_access(), first_id));
    CHECK(test, !inbox_view_thread_erased(inbox_setup_bench_access(), second_id));
}

static void inbox_setup_audit_t_erase_unknown_thread_not_found(ctest_t *test) {
    char args[128];
    CHECK(test, inbox_setup_audit_erase_seed());
    snprintf(args, sizeof args,
             "{\"thread_id\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
             "\"confirm\":\"erase thread aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}");
    inbox_setup_audit_erase_expect_notfound(test, args);
}

static void inbox_setup_audit_t_erase_already_erased_emits_erased_once(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint64_t after_first;
    CHECK(test, inbox_setup_audit_erase_seed());
    CHECK(test, inbox_setup_audit_erase_receive(0x11, 0x21, thread_id));
    inbox_setup_bench_hex(thread_id, MAIL_ID_BYTES, inbox_setup_audit_erase_hex);
    inbox_setup_audit_erase_make_confirm(inbox_setup_audit_erase_hex, inbox_setup_audit_erase_args);
    inbox_setup_audit_erase_expect_ok(test, inbox_setup_audit_erase_args,
        "{\"erased\":true,\"swept\":1,\"remaining\":0}\n", 1U);
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 1);
    CHECK_EQ_U64(test, inbox_setup_bench_removed_count(), 1);
    CHECK(test, inbox_view_thread_erased(inbox_setup_bench_access(), thread_id));
    after_first = inbox_setup_audit_state_digest();
    inbox_setup_audit_erase_expect_notfound(test, inbox_setup_audit_erase_args);
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_removed_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), after_first);
}

static void inbox_setup_audit_t_erase_batches_and_emits_erased_once(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint64_t after_second;
    CHECK(test, inbox_setup_audit_erase_seed());
    for (uint8_t tag = 1U; tag <= 65U; tag++) {
        CHECK(test, inbox_setup_audit_erase_receive(tag, 0x33, thread_id));
    }
    inbox_setup_bench_hex(thread_id, MAIL_ID_BYTES, inbox_setup_audit_erase_hex);
    inbox_setup_audit_erase_make_confirm(inbox_setup_audit_erase_hex, inbox_setup_audit_erase_args);
    inbox_setup_audit_erase_expect_ok(test, inbox_setup_audit_erase_args,
        "{\"erased\":true,\"swept\":64,\"remaining\":1}\n", 64U);
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 1);
    CHECK_EQ_U64(test, inbox_setup_bench_removed_count(), 64);
    inbox_setup_audit_erase_expect_ok(test, inbox_setup_audit_erase_args,
        "{\"erased\":true,\"swept\":1,\"remaining\":0}\n", 1U);
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_removed_count(), 1);
    CHECK(test, inbox_view_thread_erased(inbox_setup_bench_access(), thread_id));
    after_second = inbox_setup_audit_state_digest();
    inbox_setup_audit_erase_expect_notfound(test, inbox_setup_audit_erase_args);
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), after_second);
}

static void inbox_setup_audit_t_erase_expired_thread_not_found(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t ext_hash[MAIL_HASH_BYTES];
    uint8_t thread_hash[MAIL_HASH_BYTES];
    uint8_t message_id[MAIL_ID_BYTES];
    mail_message_removed removed;
    const mail_message_slot *slot;
    memset(ext_hash, 0x44, sizeof ext_hash);
    memset(thread_hash, 0x55, sizeof thread_hash);
    memset(&removed, 0, sizeof removed);
    CHECK(test, inbox_setup_audit_erase_seed());
    CHECK(test, inbox_setup_audit_erase_receive(0x44, 0x55, thread_id));
    CHECK(test, mail_messages_derive_id(1U, ext_hash, thread_hash, message_id));
    memcpy(removed.message_id, message_id, MAIL_ID_BYTES);
    memset(removed.blob_hash, (uint8_t)(0x44U ^ 0x5AU), sizeof removed.blob_hash);
    removed.removed_utc = 1769940000LL;
    removed.channel = 1U;
    removed.reason = MAIL_REMOVE_OPEN_RETENTION;
    CHECK(test, inbox_setup_audit_fold_removed(&inbox_setup_audit_erase_bench, &removed));
    slot = mail_messages_find(inbox_setup_bench_messages(), message_id);
    CHECK(test, slot != NULL);
    CHECK_EQ_U64(test, slot->state, MAIL_STATE_REMOVED);
    inbox_setup_bench_hex(thread_id, MAIL_ID_BYTES, inbox_setup_audit_erase_hex);
    inbox_setup_audit_erase_make_confirm(inbox_setup_audit_erase_hex, inbox_setup_audit_erase_args);
    inbox_setup_audit_erase_expect_notfound(test, inbox_setup_audit_erase_args);
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 0);
    CHECK(test, !inbox_view_thread_erased(inbox_setup_bench_access(), thread_id));
}

CTEST_SUITE("inbox_setup_audit_erase",
            {"erase_missing_thread_id_refused", inbox_setup_audit_t_erase_missing_thread_id_refused},
            {"erase_missing_confirm_refused", inbox_setup_audit_t_erase_missing_confirm_refused},
            {"erase_thread_id_wrong_type_refused", inbox_setup_audit_t_erase_thread_id_wrong_type_refused},
            {"erase_confirm_wrong_type_refused", inbox_setup_audit_t_erase_confirm_wrong_type_refused},
            {"erase_thread_id_duplicate_refused", inbox_setup_audit_t_erase_thread_id_duplicate_refused},
            {"erase_confirm_duplicate_refused", inbox_setup_audit_t_erase_confirm_duplicate_refused},
            {"erase_thread_id_invalid_refused", inbox_setup_audit_t_erase_thread_id_invalid_refused},
            {"erase_confirm_case_mismatch_refused", inbox_setup_audit_t_erase_confirm_case_mismatch_refused},
            {"erase_confirm_one_digit_mismatch_refused", inbox_setup_audit_t_erase_confirm_one_digit_mismatch_refused},
            {"erase_confirm_trailing_space_refused", inbox_setup_audit_t_erase_confirm_trailing_space_refused},
            {"erase_confirm_other_thread_refused", inbox_setup_audit_t_erase_confirm_other_thread_refused},
            {"erase_unknown_thread_not_found", inbox_setup_audit_t_erase_unknown_thread_not_found},
            {"erase_already_erased_emits_erased_once", inbox_setup_audit_t_erase_already_erased_emits_erased_once},
            {"erase_batches_and_emits_erased_once", inbox_setup_audit_t_erase_batches_and_emits_erased_once},
            {"erase_expired_thread_not_found", inbox_setup_audit_t_erase_expired_thread_not_found})
