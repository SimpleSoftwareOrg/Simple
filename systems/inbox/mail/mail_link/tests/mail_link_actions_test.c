#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

static mail_link_bench link_act_bench;
static char link_act_reply[512];
static char link_act_args[512];

static bool mail_link_act_call(uint16_t tool, const char *args) {
    mail_link_call_spec spec = {.caller = 1, .person = 1, .tool = tool, .args_json = args};
    return mail_link_bench_call(&link_act_bench, &spec);
}

static bool mail_link_act_seed(uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_link_msg_spec msg = {.channel = 1, .msg_tag = 0x11, .thread_tag = 0x21, .out_thread = thread_id};
    if (!mail_link_bench_open(&link_act_bench)) return false;
    if (!mail_link_bench_seed_owner(&link_act_bench, "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&link_act_bench, 1, "Owner One", "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&link_act_bench, 2, "Guest Two", "guest-two@example.invalid")) return false;
    if (!mail_link_bench_add_person(&link_act_bench, 3, "Guest Three", "guest-three@example.invalid")) return false;
    if (!mail_link_bench_add_person(&link_act_bench, 4, "Removed Four", "gone-four@example.invalid")) return false;
    if (!mail_link_bench_remove_person(&link_act_bench, 4)) return false;
    return mail_link_bench_receive(&link_act_bench, &msg);
}

static void mail_link_act_expect_err(ctest_t *test, uint16_t tool, const char *args, const char *want) {
    call_reply fixed;
    CHECK(test, mail_link_act_call(tool, args));
    CHECK(test, mail_link_bench_last_reply(&fixed, link_act_reply, sizeof link_act_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, link_act_reply, want);
}

static void mail_link_act_expect_ok(ctest_t *test, uint16_t tool, const char *args, const char *want) {
    call_reply fixed;
    CHECK(test, mail_link_act_call(tool, args));
    CHECK(test, mail_link_bench_last_reply(&fixed, link_act_reply, sizeof link_act_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_STR(test, link_act_reply, want);
}

static void t_link_and_unlink_set_and_clear_ids_only(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_thread_linked linked;
    mail_thread_unlinked unlinked;
    mail_link_viewed viewed;
    char hex[33];
    CHECK(test, mail_link_act_seed(thread_id));
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"private reason marker\","
             "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
    CHECK(test, mail_link_act_call(17, link_act_args));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
    CHECK(test, mail_link_bench_last_linked(&linked));
    CHECK_EQ_U64(test, linked.person_id, 2);
    CHECK_EQ_U64(test, linked.linked_by, 1);
    CHECK_EQ_MEM(test, linked.thread_id, 16, thread_id, 16);
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.action, 1);
    CHECK_EQ_U64(test, viewed.outcome, 1);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s\"}", hex, hex);
    CHECK(test, mail_link_act_call(18, link_act_args));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    CHECK(test, mail_link_bench_last_unlinked(&unlinked));
    CHECK_EQ_U64(test, unlinked.person_id, 2);
    CHECK_EQ_U64(test, unlinked.unlinked_by, 1);
    mail_link_act_expect_ok(test, 18, link_act_args, "Unchanged: thread is not linked to a person.\n");
}

static void t_confirm_checked_without_existence_oracle(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t missing_id[MAIL_ID_BYTES];
    char hex_live[33];
    char hex_miss[33];
    const char *want_link = "Refused: confirm must match 'link thread <thread_id> to person <person_id>'.\n";
    const char *want_unlink = "Refused: confirm must match 'unlink thread <thread_id>'.\n";
    memset(missing_id, 0x77, sizeof missing_id);
    CHECK(test, mail_link_act_seed(thread_id));
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex_live);
    mail_link_bench_hex(missing_id, MAIL_ID_BYTES, hex_miss);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"check\",\"confirm\":\"wrong\"}", hex_live);
    mail_link_act_expect_err(test, 17, link_act_args, want_link);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"check\",\"confirm\":\"wrong\"}", hex_miss);
    mail_link_act_expect_err(test, 17, link_act_args, want_link);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"confirm\":\"wrong\"}", hex_live);
    mail_link_act_expect_err(test, 18, link_act_args, want_unlink);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"confirm\":\"wrong\"}", hex_miss);
    mail_link_act_expect_err(test, 18, link_act_args, want_unlink);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"check\","
             "\"confirm\":\"link thread %s to person 2\"}", hex_miss, hex_miss);
    mail_link_act_expect_err(test, 17, link_act_args, "Not found: no such thread.\n");
}

static void t_refuses_unknown_removed_person_and_double_link(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    CHECK(test, mail_link_act_seed(thread_id));
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":4,\"reason\":\"check\","
             "\"confirm\":\"link thread %s to person 4\"}", hex, hex);
    mail_link_act_expect_err(test, 17, link_act_args, "Refused: person is unknown or removed.\n");
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":99,\"reason\":\"check\","
             "\"confirm\":\"link thread %s to person 99\"}", hex, hex);
    mail_link_act_expect_err(test, 17, link_act_args, "Refused: person is unknown or removed.\n");
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"check\","
             "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
    CHECK(test, mail_link_act_call(17, link_act_args));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":3,\"reason\":\"check\","
             "\"confirm\":\"link thread %s to person 3\"}", hex, hex);
    mail_link_act_expect_err(test, 17, link_act_args, "Refused: thread is already linked to a person.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
}

static void t_reason_validation_and_not_echoed(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    const char *want = "Refused: reason must be 1 to 128 bytes of plain UTF-8 without control characters.\n";
    CHECK(test, mail_link_act_seed(thread_id));
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"   \","
             "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
    mail_link_act_expect_err(test, 17, link_act_args, want);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"bad\\nline\","
             "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
    mail_link_act_expect_err(test, 17, link_act_args, want);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"secret-reason-word\","
             "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
    CHECK(test, mail_link_act_call(17, link_act_args));
    CHECK(test, strstr(link_act_reply, "secret-reason-word") == NULL);
    CHECK(test, strstr(link_act_reply, "Guest Two") == NULL);
    CHECK(test, strstr(link_act_reply, "guest-two") == NULL);
}

static void t_erased_and_person_removed_clear_link(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    CHECK(test, mail_link_act_seed(thread_id));
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"confirmed\","
             "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
    CHECK(test, mail_link_act_call(17, link_act_args));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
    CHECK(test, mail_link_bench_remove_person(&link_act_bench, 2));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    snprintf(link_act_args, sizeof link_act_args,
             "{\"thread_id\":\"%s\",\"person_id\":3,\"reason\":\"confirmed\","
             "\"confirm\":\"link thread %s to person 3\"}", hex, hex);
    CHECK(test, mail_link_act_call(17, link_act_args));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 3);
    CHECK(test, mail_link_bench_erase(&link_act_bench, 1, thread_id));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    mail_link_act_expect_err(test, 17, link_act_args, "Not found: no such thread.\n");
}

static void t_mail_link_sizes_and_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mail_link_audit_row), 56);
    CHECK_EQ_U64(test, sizeof(mail_link_audit_book), 229416);
    CHECK_EQ_U64(test, sizeof(mail_link_state), 229416);
    CHECK_EQ_U64(test, sizeof(mail_link_scratch), 266240);
    CHECK_EQ_U64(test, MAIL_LINK_AUDIT_ALLOWED_CAP, 2048);
    CHECK_EQ_U64(test, MAIL_LINK_AUDIT_REFUSED_CAP, 2048);
    CHECK_EQ_U64(test, MAIL_LINK_AUDIT_SINGLE_ROWS, 64);
    CHECK_EQ_U64(test, MAIL_LINK_CONFIRM_BYTES, 80);
    CHECK_EQ_U64(test, MAIL_LINK_REASON_MAX, 128);
}

CTEST_SUITE("mail_link_actions",
            {"link_and_unlink_set_and_clear_ids_only", t_link_and_unlink_set_and_clear_ids_only},
            {"confirm_checked_without_existence_oracle", t_confirm_checked_without_existence_oracle},
            {"refuses_unknown_removed_person_and_double_link", t_refuses_unknown_removed_person_and_double_link},
            {"reason_validation_and_not_echoed", t_reason_validation_and_not_echoed},
            {"erased_and_person_removed_clear_link", t_erased_and_person_removed_clear_link},
            {"mail_link_sizes_and_limits_pinned", t_mail_link_sizes_and_limits_pinned})
