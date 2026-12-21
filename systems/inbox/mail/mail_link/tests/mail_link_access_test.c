#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

static mail_link_bench link_acc_bench;
static char link_acc_reply[512];
static char link_acc_args[256];

static bool mail_link_acc_call(uint8_t caller, uint32_t person, uint16_t tool, const char *args) {
    mail_link_call_spec spec = {.caller = caller, .person = person, .tool = tool, .args_json = args};
    return mail_link_bench_call(&link_acc_bench, &spec);
}

static bool mail_link_acc_seed(uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_link_msg_spec msg = {.channel = 1, .msg_tag = 0x41, .thread_tag = 0x51, .out_thread = thread_id};
    if (!mail_link_bench_open(&link_acc_bench)) return false;
    if (!mail_link_bench_seed_owner(&link_acc_bench, "owner-link@example.invalid")) return false;
    if (!mail_link_bench_add_person(&link_acc_bench, 1, "Owner One", "owner-link@example.invalid")) return false;
    if (!mail_link_bench_add_person(&link_acc_bench, 2, "Staff Two", "staff-link@example.invalid")) return false;
    if (!mail_link_bench_add_person(&link_acc_bench, 3, "Resp Three", "resp-link@example.invalid")) return false;
    if (!mail_link_bench_add_person(&link_acc_bench, 4, "Gone Four", "gone-link@example.invalid")) return false;
    if (!mail_link_bench_remove_person(&link_acc_bench, 4)) return false;
    if (!mail_link_bench_receive(&link_acc_bench, &msg)) return false;
    return mail_link_bench_grant(&link_acc_bench, 3, thread_id);
}

static void mail_link_acc_expect_refused(ctest_t *test, const mail_link_call_spec *spec, const char *want) {
    call_reply fixed;
    mail_link_viewed viewed;
    CHECK(test, mail_link_bench_call(&link_acc_bench, spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, link_acc_reply, sizeof link_acc_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, link_acc_reply, want);
    CHECK_EQ_U64(test, mail_link_bench_viewed_count(), 1);
    CHECK_EQ_U64(test, mail_link_bench_linked_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, 2);
    CHECK_EQ_U64(test, viewed.action, (uint64_t)(spec->tool - 16));
}

static void mail_link_acc_check_roles(ctest_t *test, uint16_t tool) {
    static const uint8_t callers[6] = {1, 1, 1, 1, 2, 3};
    static const uint32_t persons[6] = {2, 3, 4, 99, 1, 1};
    static const char *const wants[6] = {
        "Refused: owner access is required.\n", "Refused: owner access is required.\n",
        "Refused: caller not permitted.\n", "Refused: caller not permitted.\n",
        "Refused: caller not permitted.\n", "Refused: caller not permitted.\n"};
    for (size_t idx = 0; idx < 6; idx++) {
        mail_link_call_spec spec = {.caller = callers[idx], .person = persons[idx],
                                    .tool = tool, .args_json = link_acc_args};
        mail_link_acc_expect_refused(test, &spec, wants[idx]);
    }
}

static void t_non_owners_and_granted_responders_refused(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    CHECK(test, mail_link_acc_seed(thread_id));
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    for (uint16_t tool = 17; tool <= 18; tool++) {
        if (tool == 17) {
            snprintf(link_acc_args, sizeof link_acc_args,
                     "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\","
                     "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
        } else {
            snprintf(link_acc_args, sizeof link_acc_args,
                     "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s\"}", hex, hex);
        }
        mail_link_acc_check_roles(test, tool);
    }
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 12);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
}

static void t_link_refused_audit_folds_after_64_rows(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    const mail_link_audit_row *newest;
    CHECK(test, mail_link_acc_seed(thread_id));
    strcpy(link_acc_args, "{}");
    for (uint32_t step = 0; step < 70; step++) {
        CHECK(test, mail_link_acc_call(1, 2, 17, link_acc_args));
    }
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 65);
    newest = mail_link_audit_newest(mail_link_bench_audit(), true, 0);
    CHECK(test, newest != NULL);
    CHECK_EQ_U64(test, newest->rest, 1);
    CHECK_EQ_U64(test, newest->calls, 6);
    CHECK_EQ_U64(test, newest->action, 0);
}

static void t_link_tools_outside_range_ignored(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_acc_seed(thread_id));
    CHECK(test, mail_link_acc_call(1, 1, 0, "{}"));
    CHECK_EQ_U64(test, mail_link_bench_viewed_count(), 0);
    CHECK(test, mail_link_acc_call(1, 1, 16, "{}"));
    CHECK_EQ_U64(test, mail_link_bench_viewed_count(), 0);
    CHECK(test, mail_link_acc_call(1, 1, 19, "{}"));
    CHECK_EQ_U64(test, mail_link_bench_viewed_count(), 0);
}

CTEST_SUITE("mail_link_access",
            {"non_owners_and_granted_responders_refused", t_non_owners_and_granted_responders_refused},
            {"link_refused_audit_folds_after_64_rows", t_link_refused_audit_folds_after_64_rows},
            {"link_tools_outside_range_ignored", t_link_tools_outside_range_ignored})
