#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_ask/tests/inbox_ask_bench.h"

static inbox_ask_bench inbox_ask_acc_b;
static char inbox_ask_acc_args[96];
static char inbox_ask_acc_text_a[256];
static char inbox_ask_acc_text_b[128];
static char inbox_ask_acc_text_c[128];
static char inbox_ask_acc_text_d[1024];

static bool inbox_ask_acc_add_people(void) {
    if (!inbox_ask_bench_add_person(&inbox_ask_acc_b, 1, "Owner One", "owner-fake@example.invalid")) return false;
    if (!inbox_ask_bench_add_person(&inbox_ask_acc_b, 2, "Staff Two", "staff-fake@example.invalid")) return false;
    if (!inbox_ask_bench_add_person(&inbox_ask_acc_b, 3, "Resp Three", "resp-fake@example.invalid")) return false;
    if (!inbox_ask_bench_add_person(&inbox_ask_acc_b, 4, "Gone Four", "gone-fake@example.invalid")) return false;
    return inbox_ask_bench_remove_person(&inbox_ask_acc_b, 4);
}

static bool inbox_ask_acc_seed(uint8_t active_thread[MAIL_ID_BYTES], uint8_t erased_thread[MAIL_ID_BYTES]) {
    mail_thread_erased erased;
    if (!inbox_ask_bench_open(&inbox_ask_acc_b)) return false;
    if (!inbox_ask_bench_seed_owner(&inbox_ask_acc_b, "owner-fake@example.invalid")) return false;
    if (!inbox_ask_acc_add_people()) return false;
    if (!inbox_ask_bench_receive(&inbox_ask_acc_b, 1, 0x11, active_thread)) return false;
    if (!inbox_ask_bench_receive(&inbox_ask_acc_b, 1, 0x22, erased_thread)) return false;
    if (!inbox_ask_bench_grant(&inbox_ask_acc_b, 3, active_thread, 1)) return false;
    memset(&erased, 0, sizeof erased);
    memcpy(erased.thread_id, erased_thread, MAIL_ID_BYTES);
    erased.erased_utc = 1769940000;
    erased.person = 1;
    return inbox_ask_bench_step(&inbox_ask_acc_b, MAIL_THREAD_ERASED, &erased, sizeof erased);
}

static void inbox_ask_acc_thread_arg(const uint8_t thread_id[MAIL_ID_BYTES], char *args) {
    char hex[33];
    inbox_ask_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    strcpy(args, "{\"thread_id\":\"");
    strcat(args, hex);
    strcat(args, "\"}");
}

static bool inbox_ask_acc_get(uint32_t person, const uint8_t thread_id[MAIL_ID_BYTES], char *out_buf, size_t cap) {
    call_reply fixed;
    inbox_ask_acc_thread_arg(thread_id, inbox_ask_acc_args);
    if (!inbox_ask_bench_call(1, person, 1, inbox_ask_acc_args)) return false;
    return inbox_ask_bench_last_reply(&fixed, out_buf, cap);
}

static void t_inbox_ask_byte_identical_not_found_oracle(ctest_t *test) {
    uint8_t active_thread[MAIL_ID_BYTES];
    uint8_t erased_thread[MAIL_ID_BYTES];
    uint8_t missing_thread[MAIL_ID_BYTES];
    memset(missing_thread, 0x99, sizeof missing_thread);
    CHECK(test, inbox_ask_acc_seed(active_thread, erased_thread));
    CHECK(test, inbox_ask_acc_get(1, missing_thread, inbox_ask_acc_text_a, sizeof inbox_ask_acc_text_a));
    CHECK(test, inbox_ask_acc_get(1, erased_thread, inbox_ask_acc_text_b, sizeof inbox_ask_acc_text_b));
    CHECK_EQ_STR(test, inbox_ask_acc_text_a, inbox_ask_acc_text_b);
    CHECK(test, inbox_ask_acc_get(2, active_thread, inbox_ask_acc_text_c, sizeof inbox_ask_acc_text_c));
    CHECK_EQ_STR(test, inbox_ask_acc_text_a, inbox_ask_acc_text_c);
    CHECK(test, inbox_ask_acc_get(3, active_thread, inbox_ask_acc_text_d, sizeof inbox_ask_acc_text_d));
    CHECK(test, strstr(inbox_ask_acc_text_d, "fate=present") != NULL);
}

typedef struct inbox_ask_acc_case {
    uint8_t caller;
    uint8_t reserved[3];
    uint32_t person;
    uint16_t tool;
    uint16_t reserved_tail[3];
    const char *want;
} inbox_ask_acc_case;

static void inbox_ask_acc_expect(ctest_t *test, const inbox_ask_acc_case *spec) {
    call_reply fixed;
    CHECK(test, inbox_ask_bench_call(spec->caller, spec->person, spec->tool, "{}"));
    CHECK(test, inbox_ask_bench_last_reply(&fixed, inbox_ask_acc_text_a, sizeof inbox_ask_acc_text_a));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, inbox_ask_acc_text_a, spec->want);
}

static void t_inbox_ask_roles_service_removed_and_audit_counts(ctest_t *test) {
    static const inbox_ask_acc_case c_reader = {.caller = 2, .person = 1, .tool = 0,
                                                .want = "Refused: caller not permitted.\n"};
    static const inbox_ask_acc_case c_logged = {.caller = 3, .person = 1, .tool = 0,
                                                .want = "Refused: caller not permitted.\n"};
    static const inbox_ask_acc_case c_gone = {.caller = 1, .person = 4, .tool = 0,
                                              .want = "Refused: caller not permitted.\n"};
    static const inbox_ask_acc_case c_staff = {.caller = 1, .person = 2, .tool = 0,
                                               .want = "Not found: no such thread.\n"};
    static const inbox_ask_acc_case c_audit = {.caller = 1, .person = 3, .tool = 10,
                                               .want = "Refused: only owners can read the audit.\n"};
    uint8_t active_thread[MAIL_ID_BYTES];
    uint8_t erased_thread[MAIL_ID_BYTES];
    mail_inbox_viewed viewed;
    CHECK(test, inbox_ask_acc_seed(active_thread, erased_thread));
    inbox_ask_acc_expect(test, &c_reader);
    CHECK(test, inbox_ask_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, 2);
    inbox_ask_acc_expect(test, &c_logged);
    inbox_ask_acc_expect(test, &c_gone);
    inbox_ask_acc_expect(test, &c_staff);
    inbox_ask_acc_expect(test, &c_audit);
    CHECK(test, inbox_ask_bench_call(1, 1, 19, "{}"));
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_INBOX_VIEWED), 6);
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_CALL_REPLY), 6);
}

static void t_inbox_ask_seen_and_dismiss_update_state(ctest_t *test) {
    uint8_t active_thread[MAIL_ID_BYTES];
    uint8_t erased_thread[MAIL_ID_BYTES];
    call_reply fixed;
    CHECK(test, inbox_ask_acc_seed(active_thread, erased_thread));
    inbox_ask_acc_thread_arg(active_thread, inbox_ask_acc_args);
    CHECK(test, inbox_ask_bench_call(1, 3, 2, inbox_ask_acc_args));
    CHECK(test, inbox_ask_bench_last_reply(&fixed, inbox_ask_acc_text_a, sizeof inbox_ask_acc_text_a));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_STR(test, inbox_ask_acc_text_a, "seen=1\n");
    CHECK(test, inbox_ask_bench_call(1, 3, 3, inbox_ask_acc_args));
    CHECK(test, inbox_ask_bench_last_reply(&fixed, inbox_ask_acc_text_a, sizeof inbox_ask_acc_text_a));
    CHECK_EQ_STR(test, inbox_ask_acc_text_a, "dismissed=1\n");
    CHECK_EQ_U64(test, inbox_ask_bench_messages(&inbox_ask_acc_b)->messages[0].state, 4);
}

static void t_inbox_ask_a_worker_is_refused(ctest_t *test) {
    uint8_t active_thread[MAIL_ID_BYTES];
    uint8_t erased_thread[MAIL_ID_BYTES];
    CHECK(test, inbox_ask_acc_seed(active_thread, erased_thread));
    for (uint8_t caller = 4; caller <= 5; caller++) {
        CHECK(test, inbox_ask_bench_call(caller, 1, 0, "{}"));
        CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_INBOX_VIEWED), 0);
        CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_CALL_REPLY), 0);
    }
}

CTEST_SUITE("inbox_ask_access",
            {"inbox_ask_byte_identical_not_found_oracle", t_inbox_ask_byte_identical_not_found_oracle},
            {"inbox_ask_roles_service_removed_and_audit_counts",
             t_inbox_ask_roles_service_removed_and_audit_counts},
            {"inbox_ask_seen_and_dismiss_update_state", t_inbox_ask_seen_and_dismiss_update_state},
            {"inbox_ask_a_worker_is_refused", t_inbox_ask_a_worker_is_refused})
