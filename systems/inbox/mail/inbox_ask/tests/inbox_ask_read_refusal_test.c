#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_ask/tests/inbox_ask_bench.h"

static inbox_ask_bench inbox_ask_read_ref_b;
static char inbox_ask_read_ref_args[256];

typedef struct inbox_ask_read_ref_want {
    uint8_t outcome;
    uint8_t audit;
    uint8_t reason;
    uint8_t reserved;
} inbox_ask_read_ref_want;

static bool inbox_ask_read_ref_seed_owner(void) {
    if (!inbox_ask_bench_open(&inbox_ask_read_ref_b)) return false;
    if (!inbox_ask_bench_seed_owner(&inbox_ask_read_ref_b, "owner-fake@example.invalid")) return false;
    return inbox_ask_bench_add_person(&inbox_ask_read_ref_b, 1, "Owner", "owner-fake@example.invalid");
}

static bool inbox_ask_read_ref_seed_thread(uint8_t thread_id[MAIL_ID_BYTES]) {
    if (!inbox_ask_read_ref_seed_owner()) return false;
    return inbox_ask_bench_receive(&inbox_ask_read_ref_b, 1, 0x51, thread_id);
}

static void inbox_ask_read_ref_expect(ctest_t *test, const inbox_ask_read_ref_want *want, uint32_t action_before) {
    mail_inbox_answered answered;
    mail_inbox_viewed viewed;
    CHECK(test, inbox_ask_bench_last_answered(&answered));
    CHECK_EQ_U64(test, answered.outcome, want->outcome);
    CHECK_EQ_U64(test, answered.reply_reason, want->reason);
    CHECK(test, inbox_ask_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, want->audit);
    CHECK_EQ_U64(test, inbox_ask_bench_action_count(), action_before);
}

static void inbox_ask_read_ref_format_mark(const uint8_t thread_id[MAIL_ID_BYTES],
                                           const uint8_t message_id[MAIL_ID_BYTES], char *out) {
    char thread_hex[33];
    char message_hex[33];
    inbox_ask_bench_hex(thread_id, MAIL_ID_BYTES, thread_hex);
    inbox_ask_bench_hex(message_id, MAIL_ID_BYTES, message_hex);
    strcpy(out, "{\"thread_id\":\"");
    strcat(out, thread_hex);
    strcat(out, "\",\"message_id\":\"");
    strcat(out, message_hex);
    strcat(out, "\"}");
}

static bool inbox_ask_read_ref_message_id(uint8_t tag, uint8_t out[MAIL_ID_BYTES]) {
    uint8_t hash[MAIL_HASH_BYTES];
    memset(hash, tag, sizeof hash);
    return mail_messages_derive_id(1, hash, hash, out);
}

static void t_inbox_ask_refuses_mark_single_unknown_message(ctest_t *test) {
    static const inbox_ask_read_ref_want want = {.outcome = 3, .audit = 3, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t unknown_message[MAIL_ID_BYTES];
    uint32_t before;
    memset(unknown_message, 0x77, sizeof unknown_message);
    CHECK(test, inbox_ask_read_ref_seed_thread(thread_id));
    inbox_ask_read_ref_format_mark(thread_id, unknown_message, inbox_ask_read_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 2, inbox_ask_read_ref_args));
    inbox_ask_read_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_mark_single_wrong_thread(ctest_t *test) {
    static const inbox_ask_read_ref_want want = {.outcome = 3, .audit = 3, .reason = 0};
    uint8_t first_thread[MAIL_ID_BYTES];
    uint8_t second_thread[MAIL_ID_BYTES];
    uint8_t second_message[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_read_ref_seed_thread(first_thread));
    CHECK(test, inbox_ask_bench_receive(&inbox_ask_read_ref_b, 1, 0x52, second_thread));
    CHECK(test, inbox_ask_read_ref_message_id(0x52, second_message));
    inbox_ask_read_ref_format_mark(first_thread, second_message, inbox_ask_read_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 2, inbox_ask_read_ref_args));
    inbox_ask_read_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_mark_single_unchanged(ctest_t *test) {
    static const inbox_ask_read_ref_want want = {.outcome = 5, .audit = 1, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t message_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_read_ref_seed_thread(thread_id));
    CHECK(test, inbox_ask_read_ref_message_id(0x51, message_id));
    inbox_ask_read_ref_format_mark(thread_id, message_id, inbox_ask_read_ref_args);
    CHECK(test, inbox_ask_bench_call(1, 1, 2, inbox_ask_read_ref_args));
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_MARK_SEEN), 1);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 2, inbox_ask_read_ref_args));
    inbox_ask_read_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_audit_show_wrong_type(ctest_t *test) {
    static const inbox_ask_read_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_read_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 10, "{\"show\":7}"));
    inbox_ask_read_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_audit_show_unknown_value(ctest_t *test) {
    static const inbox_ask_read_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_read_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 10, "{\"show\":\"bogus\"}"));
    inbox_ask_read_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_audit_day_invalid(ctest_t *test) {
    static const inbox_ask_read_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_read_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 10, "{\"from_day\":2147483648}"));
    inbox_ask_read_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_audit_days_reversed(ctest_t *test) {
    static const inbox_ask_read_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_read_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 10, "{\"from_day\":2,\"to_day\":1}"));
    inbox_ask_read_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_audit_person_invalid(ctest_t *test) {
    static const inbox_ask_read_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_read_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 10, "{\"person\":0}"));
    inbox_ask_read_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_audit_action_invalid(ctest_t *test) {
    static const inbox_ask_read_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_read_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 10, "{\"audit_action\":12}"));
    inbox_ask_read_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_audit_thread_invalid(ctest_t *test) {
    static const inbox_ask_read_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_read_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 10, "{\"thread_id\":\"zz\"}"));
    inbox_ask_read_ref_expect(test, &want, before);
}

CTEST_SUITE("inbox_ask_read_refusals",
            {"inbox_ask_refuses_mark_single_unknown_message", t_inbox_ask_refuses_mark_single_unknown_message},
            {"inbox_ask_refuses_mark_single_wrong_thread", t_inbox_ask_refuses_mark_single_wrong_thread},
            {"inbox_ask_refuses_mark_single_unchanged", t_inbox_ask_refuses_mark_single_unchanged},
            {"inbox_ask_refuses_audit_show_wrong_type", t_inbox_ask_refuses_audit_show_wrong_type},
            {"inbox_ask_refuses_audit_show_unknown_value", t_inbox_ask_refuses_audit_show_unknown_value},
            {"inbox_ask_refuses_audit_day_invalid", t_inbox_ask_refuses_audit_day_invalid},
            {"inbox_ask_refuses_audit_days_reversed", t_inbox_ask_refuses_audit_days_reversed},
            {"inbox_ask_refuses_audit_person_invalid", t_inbox_ask_refuses_audit_person_invalid},
            {"inbox_ask_refuses_audit_action_invalid", t_inbox_ask_refuses_audit_action_invalid},
            {"inbox_ask_refuses_audit_thread_invalid", t_inbox_ask_refuses_audit_thread_invalid})
