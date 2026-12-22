#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_ask/tests/inbox_ask_bench.h"

static inbox_ask_bench inbox_ask_ref_b;
static char inbox_ask_ref_args[512];
static char inbox_ask_ref_text[256];

typedef struct inbox_ask_ref_want {
    uint8_t outcome;
    uint8_t audit;
    uint8_t reason;
    uint8_t reserved;
} inbox_ask_ref_want;

static bool inbox_ask_ref_seed_owner(void) {
    if (!inbox_ask_bench_open(&inbox_ask_ref_b)) return false;
    if (!inbox_ask_bench_seed_owner(&inbox_ask_ref_b, "owner-fake@example.invalid")) return false;
    if (!inbox_ask_bench_add_person(&inbox_ask_ref_b, 1, "Owner", "owner-fake@example.invalid")) return false;
    if (!inbox_ask_bench_add_person(&inbox_ask_ref_b, 2, "Staff", "staff-fake@example.invalid")) return false;
    return inbox_ask_bench_add_person(&inbox_ask_ref_b, 3, "Resp", "resp-fake@example.invalid");
}

static bool inbox_ask_ref_seed_thread(uint8_t thread_id[MAIL_ID_BYTES]) {
    if (!inbox_ask_ref_seed_owner()) return false;
    return inbox_ask_bench_receive(&inbox_ask_ref_b, 1, 0x51, thread_id);
}

static void inbox_ask_ref_expect(ctest_t *test, const inbox_ask_ref_want *want, uint32_t action_before) {
    mail_inbox_answered answered;
    mail_inbox_viewed viewed;
    CHECK(test, inbox_ask_bench_last_answered(&answered));
    CHECK_EQ_U64(test, answered.outcome, want->outcome);
    CHECK_EQ_U64(test, answered.reply_reason, want->reason);
    CHECK(test, inbox_ask_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, want->audit);
    CHECK_EQ_U64(test, inbox_ask_bench_action_count(), action_before);
}

static void inbox_ask_ref_format_one_string(const char *name, const char *value, char *out) {
    strcpy(out, "{\"");
    strcat(out, name);
    strcat(out, "\":\"");
    strcat(out, value);
    strcat(out, "\"}");
}

static void inbox_ask_ref_format_thread(const uint8_t thread_id[MAIL_ID_BYTES], char *out) {
    char thread_hex[33];
    inbox_ask_bench_hex(thread_id, MAIL_ID_BYTES, thread_hex);
    inbox_ask_ref_format_one_string("thread_id", thread_hex, out);
}

static void inbox_ask_ref_format_mark_args(const uint8_t thread_id[MAIL_ID_BYTES], const char *message_json,
                                           char *out) {
    char thread_hex[33];
    inbox_ask_bench_hex(thread_id, MAIL_ID_BYTES, thread_hex);
    strcpy(out, "{\"thread_id\":\"");
    strcat(out, thread_hex);
    strcat(out, "\",\"message_id\":");
    strcat(out, message_json);
    strcat(out, "}");
}

static void inbox_ask_ref_format_draft_prefix(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_byte,
                                              char *out) {
    char thread_hex[33];
    char nonce_hex[33];
    uint8_t nonce[MAIL_ID_BYTES];
    memset(nonce, nonce_byte, sizeof nonce);
    inbox_ask_bench_hex(thread_id, MAIL_ID_BYTES, thread_hex);
    inbox_ask_bench_hex(nonce, MAIL_ID_BYTES, nonce_hex);
    strcpy(out, "{\"thread_id\":\"");
    strcat(out, thread_hex);
    strcat(out, "\",\"nonce\":\"");
    strcat(out, nonce_hex);
    strcat(out, "\"");
}

static void inbox_ask_ref_format_draft_blob(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_byte,
                                            const char *blob_json, char *out) {
    inbox_ask_ref_format_draft_prefix(thread_id, nonce_byte, out);
    strcat(out, ",\"text_blob\":");
    strcat(out, blob_json);
    strcat(out, "}");
}

static void inbox_ask_ref_hash_hex(uint8_t byte, char *out) {
    uint8_t hash[MAIL_HASH_BYTES];
    memset(hash, byte, sizeof hash);
    inbox_ask_bench_hex(hash, MAIL_HASH_BYTES, out);
}

static void inbox_ask_ref_blob_text(const char *hash_text, const char *bytes_text, char *out) {
    strcpy(out, "{\"hash\":\"");
    strcat(out, hash_text);
    strcat(out, "\",\"bytes\":");
    strcat(out, bytes_text);
    strcat(out, "}");
}

static void t_inbox_ask_refuses_invalid_call_ticket(ctest_t *test) {
    inbox_ask_bench_call_spec caller_spec = {.caller = 0, .person = 1, .tool = 0, .system = 8,
                                             .slot = MAIL_SCOPE, .args_json = "{}"};
    inbox_ask_bench_call_spec tool_spec = {.caller = 1, .person = 1, .tool = 160, .system = 8,
                                           .slot = MAIL_SCOPE, .args_json = "{}"};
    CHECK(test, inbox_ask_ref_seed_owner());
    CHECK(test, !inbox_ask_bench_call_with(&inbox_ask_ref_b, &caller_spec));
    CHECK(test, !inbox_ask_bench_call_with(&inbox_ask_ref_b, &tool_spec));
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_INBOX_VIEWED), 0);
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_INBOX_ANSWERED), 0);
}

static void t_inbox_ask_refuses_wrong_address_system_silently(ctest_t *test) {
    inbox_ask_bench_call_spec spec = {.caller = 1, .person = 1, .tool = 0, .system = 9,
                                      .slot = MAIL_SCOPE, .args_json = "{}"};
    CHECK(test, inbox_ask_ref_seed_owner());
    CHECK(test, inbox_ask_bench_call_with(&inbox_ask_ref_b, &spec));
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_INBOX_VIEWED), 0);
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_INBOX_ANSWERED), 0);
}

static void t_inbox_ask_refuses_wrong_address_slot_silently(ctest_t *test) {
    inbox_ask_bench_call_spec spec = {.caller = 1, .person = 1, .tool = 0, .system = 8,
                                      .slot = 2, .args_json = "{}"};
    CHECK(test, inbox_ask_ref_seed_owner());
    CHECK(test, inbox_ask_bench_call_with(&inbox_ask_ref_b, &spec));
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_INBOX_VIEWED), 0);
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_INBOX_ANSWERED), 0);
}

static void t_inbox_ask_ignores_setup_and_link_tool_range(ctest_t *test) {
    CHECK(test, inbox_ask_ref_seed_owner());
    for (uint16_t tool = 11; tool <= 18; tool++) {
        CHECK(test, inbox_ask_bench_call(1, 1, tool, "{}"));
    }
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_INBOX_VIEWED), 0);
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_INBOX_ANSWERED), 0);
}

static void t_inbox_ask_refuses_unknown_tool(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 7, .audit = 2, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 19, "{}"));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_person_zero_caller(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 2, .audit = 2, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 0, 0, "{}"));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_unknown_person_caller(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 2, .audit = 2, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 99, 0, "{}"));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_malformed_json_arguments(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 0, "{"));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_non_object_arguments(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 0, "[]"));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_unknown_argument(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 0, "{\"bogus\":1}"));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_missing_thread_argument(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 1, "{}"));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_wrong_type_thread_argument(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 1, "{\"thread_id\":7}"));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_short_thread_argument(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_one_string("thread_id", "00", inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 1, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_non_hex_thread_argument(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_one_string("thread_id", "zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz", inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 1, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_all_zero_thread_argument(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_one_string("thread_id", "00000000000000000000000000000000", inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 1, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_wrong_type_optional_hex(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_thread(thread_id));
    inbox_ask_ref_format_mark_args(thread_id, "7", inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 2, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_malformed_optional_hex(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_thread(thread_id));
    inbox_ask_ref_format_mark_args(thread_id, "\"zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz\"", inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 2, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_all_zero_optional_hex(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_thread(thread_id));
    inbox_ask_ref_format_mark_args(thread_id, "\"00000000000000000000000000000000\"", inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 2, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_missing_text_blob(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t before;
    memset(thread_id, 0x11, sizeof thread_id);
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_draft_prefix(thread_id, 0x11, inbox_ask_ref_args);
    strcat(inbox_ask_ref_args, "}");
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_text_blob_wrong_type(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t before;
    memset(thread_id, 0x11, sizeof thread_id);
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_draft_blob(thread_id, 0x11, "null", inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_text_blob_unknown_key(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t before;
    memset(thread_id, 0x11, sizeof thread_id);
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_draft_blob(thread_id, 0x11, "{\"extra\":1}", inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_text_blob_hash_missing(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    uint32_t before;
    memset(thread_id, 0x11, sizeof thread_id);
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_draft_blob(thread_id, 0x11, "{\"bytes\":40}", inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_text_blob_hash_malformed(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    char blob_json[128];
    char bad_hash[65];
    uint32_t before;
    memset(thread_id, 0x11, sizeof thread_id);
    memset(bad_hash, 'z', 64);
    bad_hash[64] = '\0';
    inbox_ask_ref_blob_text(bad_hash, "40", blob_json);
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_draft_blob(thread_id, 0x11, blob_json, inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_text_blob_bytes_invalid(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    char hash_hex[65];
    char blob_json[128];
    uint32_t before;
    memset(thread_id, 0x11, sizeof thread_id);
    inbox_ask_ref_hash_hex(0xaa, hash_hex);
    inbox_ask_ref_blob_text(hash_hex, "\"x\"", blob_json);
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_draft_blob(thread_id, 0x11, blob_json, inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_text_blob_bytes_over_limit(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    char hash_hex[65];
    char blob_json[128];
    uint32_t before;
    memset(thread_id, 0x11, sizeof thread_id);
    inbox_ask_ref_hash_hex(0xaa, hash_hex);
    inbox_ask_ref_blob_text(hash_hex, "1048577", blob_json);
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_draft_blob(thread_id, 0x11, blob_json, inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_inline_text_unknown_key(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint8_t thread_id[MAIL_ID_BYTES];
    char hash_hex[65];
    char blob_json[128];
    call_reply fixed;
    uint32_t before;
    memset(thread_id, 0x11, sizeof thread_id);
    inbox_ask_ref_hash_hex(0xaa, hash_hex);
    inbox_ask_ref_blob_text(hash_hex, "40", blob_json);
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_draft_prefix(thread_id, 0x11, inbox_ask_ref_args);
    strcat(inbox_ask_ref_args, ",\"text_blob\":");
    strcat(inbox_ask_ref_args, blob_json);
    strcat(inbox_ask_ref_args, ",\"text\":\"secret\"}");
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
    CHECK(test, inbox_ask_bench_last_reply(&fixed, inbox_ask_ref_text, sizeof inbox_ask_ref_text));
    CHECK(test, strstr(inbox_ask_ref_text, "secret") == NULL);
}

static void t_inbox_ask_refuses_invalid_offset(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 4, .audit = 4, .reason = 0};
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_owner());
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 0, "{\"offset\":2049}"));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_unpermitted_thread(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 3, .audit = 2, .reason = 0};
    uint8_t permitted_thread[MAIL_ID_BYTES];
    uint8_t other_thread[MAIL_ID_BYTES];
    uint32_t before;
    CHECK(test, inbox_ask_ref_seed_thread(permitted_thread));
    CHECK(test, inbox_ask_bench_grant(&inbox_ask_ref_b, 3, permitted_thread, 1));
    CHECK(test, inbox_ask_bench_receive(&inbox_ask_ref_b, 1, 0x52, other_thread));
    inbox_ask_ref_format_thread(other_thread, inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 3, 1, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

static void t_inbox_ask_refuses_missing_thread_code(ctest_t *test) {
    static const inbox_ask_ref_want want = {.outcome = 3, .audit = 3, .reason = 0};
    uint8_t missing_thread[MAIL_ID_BYTES];
    uint32_t before;
    memset(missing_thread, 0x99, sizeof missing_thread);
    CHECK(test, inbox_ask_ref_seed_owner());
    inbox_ask_ref_format_thread(missing_thread, inbox_ask_ref_args);
    before = inbox_ask_bench_action_count();
    CHECK(test, inbox_ask_bench_call(1, 1, 1, inbox_ask_ref_args));
    inbox_ask_ref_expect(test, &want, before);
}

CTEST_SUITE("inbox_ask_refusals",
            {"inbox_ask_refuses_invalid_call_ticket", t_inbox_ask_refuses_invalid_call_ticket},
            {"inbox_ask_refuses_wrong_address_system_silently", t_inbox_ask_refuses_wrong_address_system_silently},
            {"inbox_ask_refuses_wrong_address_slot_silently", t_inbox_ask_refuses_wrong_address_slot_silently},
            {"inbox_ask_ignores_setup_and_link_tool_range", t_inbox_ask_ignores_setup_and_link_tool_range},
            {"inbox_ask_refuses_unknown_tool", t_inbox_ask_refuses_unknown_tool},
            {"inbox_ask_refuses_person_zero_caller", t_inbox_ask_refuses_person_zero_caller},
            {"inbox_ask_refuses_unknown_person_caller", t_inbox_ask_refuses_unknown_person_caller},
            {"inbox_ask_refuses_malformed_json_arguments", t_inbox_ask_refuses_malformed_json_arguments},
            {"inbox_ask_refuses_non_object_arguments", t_inbox_ask_refuses_non_object_arguments},
            {"inbox_ask_refuses_unknown_argument", t_inbox_ask_refuses_unknown_argument},
            {"inbox_ask_refuses_missing_thread_argument", t_inbox_ask_refuses_missing_thread_argument},
            {"inbox_ask_refuses_wrong_type_thread_argument", t_inbox_ask_refuses_wrong_type_thread_argument},
            {"inbox_ask_refuses_short_thread_argument", t_inbox_ask_refuses_short_thread_argument},
            {"inbox_ask_refuses_non_hex_thread_argument", t_inbox_ask_refuses_non_hex_thread_argument},
            {"inbox_ask_refuses_all_zero_thread_argument", t_inbox_ask_refuses_all_zero_thread_argument},
            {"inbox_ask_refuses_wrong_type_optional_hex", t_inbox_ask_refuses_wrong_type_optional_hex},
            {"inbox_ask_refuses_malformed_optional_hex", t_inbox_ask_refuses_malformed_optional_hex},
            {"inbox_ask_refuses_all_zero_optional_hex", t_inbox_ask_refuses_all_zero_optional_hex},
            {"inbox_ask_refuses_missing_text_blob", t_inbox_ask_refuses_missing_text_blob},
            {"inbox_ask_refuses_text_blob_wrong_type", t_inbox_ask_refuses_text_blob_wrong_type},
            {"inbox_ask_refuses_text_blob_unknown_key", t_inbox_ask_refuses_text_blob_unknown_key},
            {"inbox_ask_refuses_text_blob_hash_missing", t_inbox_ask_refuses_text_blob_hash_missing},
            {"inbox_ask_refuses_text_blob_hash_malformed", t_inbox_ask_refuses_text_blob_hash_malformed},
            {"inbox_ask_refuses_text_blob_bytes_invalid", t_inbox_ask_refuses_text_blob_bytes_invalid},
            {"inbox_ask_refuses_text_blob_bytes_over_limit", t_inbox_ask_refuses_text_blob_bytes_over_limit},
            {"inbox_ask_refuses_inline_text_unknown_key", t_inbox_ask_refuses_inline_text_unknown_key},
            {"inbox_ask_refuses_invalid_offset", t_inbox_ask_refuses_invalid_offset},
            {"inbox_ask_refuses_unpermitted_thread", t_inbox_ask_refuses_unpermitted_thread},
            {"inbox_ask_refuses_missing_thread_code", t_inbox_ask_refuses_missing_thread_code})
