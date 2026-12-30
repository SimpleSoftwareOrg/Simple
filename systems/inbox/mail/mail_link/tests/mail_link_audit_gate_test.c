#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

static mail_link_bench mail_link_audit_gate_bench;
static char mail_link_audit_gate_reply[512];
static char mail_link_audit_gate_args[512];

static bool mail_link_audit_gate_seed(uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_link_msg_spec msg = {.channel = 1, .msg_tag = 0x11, .thread_tag = 0x21, .out_thread = thread_id};
    if (!mail_link_bench_open(&mail_link_audit_gate_bench)) return false;
    if (!mail_link_bench_seed_owner(&mail_link_audit_gate_bench, "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_gate_bench, 1, "Owner One", "owner-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_gate_bench, 2, "Staff Two", "staff-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_gate_bench, 3, "Resp Three", "resp-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_gate_bench, 4, "Gone Four", "gone-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_remove_person(&mail_link_audit_gate_bench, 4)) return false;
    return mail_link_bench_receive(&mail_link_audit_gate_bench, &msg);
}

static call_request mail_link_audit_gate_request(void) {
    return (call_request){.ticket = {.conn = 1U, .person = 1U, .tool = 17U, .caller = 1U},
                          .starts = 1U, .address = {.system = 8U, .slot = 1U}, .args_bytes = 2U};
}

static void mail_link_audit_gate_expect_silent(ctest_t *test, const call_request *request, const char *args,
                                               uint32_t tail_bytes) {
    call_reply fixed;
    CHECK(test, mail_link_audit_bench_call_raw(&mail_link_audit_gate_bench, request, args, tail_bytes));
    CHECK(test, !mail_link_bench_last_reply(&fixed, mail_link_audit_gate_reply,
                                            sizeof mail_link_audit_gate_reply));
    CHECK_EQ_U64(test, mail_link_bench_viewed_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_linked_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 0);
}

static void mail_link_audit_gate_expect_invalid(ctest_t *test, const call_request *request, const char *args,
                                                uint32_t tail_bytes) {
    call_reply fixed;
    CHECK(test, !mail_link_audit_bench_call_raw(&mail_link_audit_gate_bench, request, args, tail_bytes));
    CHECK(test, !mail_link_bench_last_reply(&fixed, mail_link_audit_gate_reply,
                                            sizeof mail_link_audit_gate_reply));
    CHECK_EQ_U64(test, mail_link_bench_viewed_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_linked_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 0);
}

static void mail_link_audit_gate_format_link(const uint8_t thread_id[MAIL_ID_BYTES], char *out) {
    char hex[33];
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(out, 512, "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\","
                       "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
}

static void mail_link_audit_gate_format_unlink(const uint8_t thread_id[MAIL_ID_BYTES], char *out) {
    char hex[33];
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(out, 512, "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s\"}", hex, hex);
}

static void mail_link_audit_gate_expect_refused(ctest_t *test, const mail_link_call_spec *spec,
                                                const char *want) {
    call_reply fixed;
    mail_link_viewed viewed;
    CHECK(test, mail_link_bench_call(&mail_link_audit_gate_bench, spec));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_gate_reply,
                                           sizeof mail_link_audit_gate_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, mail_link_audit_gate_reply, want);
    CHECK_EQ_U64(test, mail_link_bench_viewed_count(), 1);
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, 2);
    CHECK_EQ_U64(test, viewed.action, (uint64_t)(spec->tool - 16));
    CHECK_EQ_U64(test, mail_link_bench_linked_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), false), 0);
}

static void mail_link_audit_gate_refuses_both_tools_for_role(ctest_t *test, uint8_t caller, uint32_t person,
                                                             const char *wanted_reply) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_format_link(thread_id, mail_link_audit_gate_args);
    mail_link_call_spec link_spec = {.caller = caller, .person = person, .tool = 17,
                                     .args_json = mail_link_audit_gate_args};
    mail_link_audit_gate_expect_refused(test, &link_spec, wanted_reply);
    mail_link_audit_gate_format_unlink(thread_id, mail_link_audit_gate_args);
    mail_link_call_spec unlink_spec = {.caller = caller, .person = person, .tool = 18,
                                       .args_json = mail_link_audit_gate_args};
    mail_link_audit_gate_expect_refused(test, &unlink_spec, wanted_reply);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 2);
}

static void mail_link_audit_gate_refuses_ticket_caller_zero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.ticket.caller = 0U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_invalid(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_ticket_caller_above_inbox(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.ticket.caller = 6U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_invalid(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_is_silent_for_the_workers(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    request.ticket.caller = 4U;
    mail_link_audit_gate_expect_silent(test, &request, "{}", 2U);
    request.ticket.caller = 5U;
    mail_link_audit_gate_expect_silent(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_ticket_tool_above_max(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.ticket.tool = 160U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_invalid(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_ticket_reserved_nonzero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.ticket.reserved = 1U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_invalid(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_ticket_args_bytes_above_max(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.args_bytes = 65473U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_invalid(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_address_system_zero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.address.system = 0U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_invalid(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_address_system_above_max(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.address.system = 17U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_invalid(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_address_other_system(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.address.system = 9U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_silent(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_address_slot_zero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.address.slot = 0U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_invalid(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_address_other_slot(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.address.slot = 2U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_silent(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_tools_outside_link_range(ctest_t *test) {
    static const uint16_t tools[] = {0U, 1U, 16U, 19U, 159U};
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    for (size_t index = 0; index < sizeof tools / sizeof tools[0]; index++) {
        call_request request = mail_link_audit_gate_request();
        request.ticket.tool = tools[index];
        mail_link_audit_gate_expect_silent(test, &request, "{}", 2U);
    }
}

static void mail_link_audit_gate_refuses_mismatched_args_length(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    request.args_bytes = 3U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    mail_link_audit_gate_expect_invalid(test, &request, "{}", 2U);
}

static void mail_link_audit_gate_refuses_empty_arguments_tail(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request = mail_link_audit_gate_request();
    call_reply fixed;
    mail_link_viewed viewed;
    request.args_bytes = 0U;
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    CHECK(test, mail_link_audit_bench_call_raw(&mail_link_audit_gate_bench, &request, NULL, 0U));
    CHECK(test, mail_link_bench_last_reply(&fixed, mail_link_audit_gate_reply,
                                           sizeof mail_link_audit_gate_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, mail_link_audit_gate_reply, "Invalid: malformed JSON arguments.\n");
    CHECK(test, mail_link_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, 4);
    CHECK_EQ_U64(test, mail_link_bench_linked_count(), 0);
    CHECK_EQ_U64(test, mail_link_bench_unlinked_count(), 0);
}

static void mail_link_audit_gate_refuses_staff_owner_access(ctest_t *test) {
    mail_link_audit_gate_refuses_both_tools_for_role(test, 1U, 2U, "Refused: owner access is required.\n");
}

static void mail_link_audit_gate_refuses_granted_responder_owner_access(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    CHECK(test, mail_link_bench_grant(&mail_link_audit_gate_bench, 3U, thread_id));
    mail_link_audit_gate_format_link(thread_id, mail_link_audit_gate_args);
    mail_link_call_spec link_spec = {.caller = 1U, .person = 3U, .tool = 17,
                                     .args_json = mail_link_audit_gate_args};
    mail_link_audit_gate_expect_refused(test, &link_spec, "Refused: owner access is required.\n");
    mail_link_audit_gate_format_unlink(thread_id, mail_link_audit_gate_args);
    mail_link_call_spec unlink_spec = {.caller = 1U, .person = 3U, .tool = 18,
                                       .args_json = mail_link_audit_gate_args};
    mail_link_audit_gate_expect_refused(test, &unlink_spec, "Refused: owner access is required.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 2);
}

static void mail_link_audit_gate_refuses_removed_owner(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    CHECK(test, mail_link_audit_gate_seed(thread_id));
    CHECK(test, mail_link_bench_remove_person(&mail_link_audit_gate_bench, 1U));
    mail_link_audit_gate_format_link(thread_id, mail_link_audit_gate_args);
    mail_link_call_spec link_spec = {.caller = 1U, .person = 1U, .tool = 17,
                                     .args_json = mail_link_audit_gate_args};
    mail_link_audit_gate_expect_refused(test, &link_spec, "Refused: caller not permitted.\n");
    mail_link_audit_gate_format_unlink(thread_id, mail_link_audit_gate_args);
    mail_link_call_spec unlink_spec = {.caller = 1U, .person = 1U, .tool = 18,
                                       .args_json = mail_link_audit_gate_args};
    mail_link_audit_gate_expect_refused(test, &unlink_spec, "Refused: caller not permitted.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
    CHECK_EQ_U64(test, mail_link_audit_held(mail_link_bench_audit(), true), 2);
}

static void mail_link_audit_gate_refuses_service_caller(ctest_t *test) {
    mail_link_audit_gate_refuses_both_tools_for_role(test, 2U, 1U, "Refused: caller not permitted.\n");
}

static void mail_link_audit_gate_refuses_logged_caller(ctest_t *test) {
    mail_link_audit_gate_refuses_both_tools_for_role(test, 3U, 1U, "Refused: caller not permitted.\n");
}

static void mail_link_audit_gate_refuses_person_zero_caller(ctest_t *test) {
    mail_link_audit_gate_refuses_both_tools_for_role(test, 1U, 0U, "Refused: caller not permitted.\n");
}

static void mail_link_audit_gate_refuses_person_over_cap_caller(ctest_t *test) {
    mail_link_audit_gate_refuses_both_tools_for_role(test, 1U, 129U, "Refused: caller not permitted.\n");
}

static void mail_link_audit_gate_refuses_removed_person_caller(ctest_t *test) {
    mail_link_audit_gate_refuses_both_tools_for_role(test, 1U, 4U, "Refused: caller not permitted.\n");
}

CTEST_SUITE("mail_link_audit_gate",
            {"refuses_ticket_caller_zero", mail_link_audit_gate_refuses_ticket_caller_zero},
            {"refuses_ticket_caller_above_inbox", mail_link_audit_gate_refuses_ticket_caller_above_inbox},
            {"is_silent_for_the_workers", mail_link_audit_gate_is_silent_for_the_workers},
            {"refuses_ticket_tool_above_max", mail_link_audit_gate_refuses_ticket_tool_above_max},
            {"refuses_ticket_reserved_nonzero", mail_link_audit_gate_refuses_ticket_reserved_nonzero},
            {"refuses_ticket_args_bytes_above_max", mail_link_audit_gate_refuses_ticket_args_bytes_above_max},
            {"refuses_address_system_zero", mail_link_audit_gate_refuses_address_system_zero},
            {"refuses_address_system_above_max", mail_link_audit_gate_refuses_address_system_above_max},
            {"refuses_address_other_system", mail_link_audit_gate_refuses_address_other_system},
            {"refuses_address_slot_zero", mail_link_audit_gate_refuses_address_slot_zero},
            {"refuses_address_other_slot", mail_link_audit_gate_refuses_address_other_slot},
            {"refuses_tools_outside_link_range", mail_link_audit_gate_refuses_tools_outside_link_range},
            {"refuses_mismatched_args_length", mail_link_audit_gate_refuses_mismatched_args_length},
            {"refuses_empty_arguments_tail", mail_link_audit_gate_refuses_empty_arguments_tail},
            {"refuses_staff_owner_access", mail_link_audit_gate_refuses_staff_owner_access},
            {"refuses_granted_responder_owner_access",
             mail_link_audit_gate_refuses_granted_responder_owner_access},
            {"refuses_removed_owner", mail_link_audit_gate_refuses_removed_owner},
            {"refuses_service_caller", mail_link_audit_gate_refuses_service_caller},
            {"refuses_logged_caller", mail_link_audit_gate_refuses_logged_caller},
            {"refuses_person_zero_caller", mail_link_audit_gate_refuses_person_zero_caller},
            {"refuses_person_over_cap_caller", mail_link_audit_gate_refuses_person_over_cap_caller},
            {"refuses_removed_person_caller", mail_link_audit_gate_refuses_removed_person_caller})
