#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_setup/tests/inbox_setup_bench.h"

static inbox_setup_bench inbox_setup_audit_envelope_bench;
static char inbox_setup_audit_envelope_reply[512];

typedef struct inbox_setup_audit_envelope_spec {
    uint8_t caller;
    uint16_t tool;
    uint8_t outcome;
    uint8_t reserved;
    uint32_t person;
    const char *args_json;
    const char *want_text;
} inbox_setup_audit_envelope_spec;

static bool inbox_setup_audit_envelope_seed(void) {
    if (!inbox_setup_bench_open(&inbox_setup_audit_envelope_bench)) return false;
    if (!inbox_setup_bench_seed_owner(&inbox_setup_audit_envelope_bench, "owner-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&inbox_setup_audit_envelope_bench, 1, "Owner One",
                                      "owner-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&inbox_setup_audit_envelope_bench, 2, "Staff Two",
                                      "staff-fake@example.invalid")) return false;
    if (!inbox_setup_bench_add_person(&inbox_setup_audit_envelope_bench, 3, "Gone Three",
                                      "gone-fake@example.invalid")) return false;
    return inbox_setup_bench_remove_person(&inbox_setup_audit_envelope_bench, 3);
}

static void inbox_setup_audit_envelope_check(ctest_t *test, const inbox_setup_audit_envelope_spec *expected) {
    call_reply fixed;
    mail_setup_viewed viewed;
    uint64_t before = inbox_setup_audit_state_digest();
    inbox_setup_call_spec call = {.caller = expected->caller, .person = expected->person,
                                  .tool = expected->tool, .args_json = expected->args_json};
    CHECK(test, inbox_setup_bench_call(&inbox_setup_audit_envelope_bench, &call));
    CHECK(test, inbox_setup_bench_last_reply(&fixed, inbox_setup_audit_envelope_reply,
                                             sizeof inbox_setup_audit_envelope_reply));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, inbox_setup_audit_envelope_reply, expected->want_text);
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 2);
    CHECK(test, inbox_setup_bench_last_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, expected->outcome);
    CHECK_EQ_U64(test, viewed.action, expected->tool - 10);
    CHECK_EQ_U64(test, viewed.person, expected->person);
    CHECK_EQ_U64(test, viewed.caller, expected->caller);
    CHECK_EQ_U64(test, inbox_setup_bench_access_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_window_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_retention_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_removed_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), before);
}

static void inbox_setup_audit_envelope_expect_invalid(ctest_t *test, uint16_t tool, const char *args,
                                                      const char *want) {
    inbox_setup_audit_envelope_spec expected = {.caller = 1, .tool = tool,
        .outcome = MAIL_INBOX_AUDIT_INVALID, .person = 1, .args_json = args, .want_text = want};
    inbox_setup_audit_envelope_check(test, &expected);
}

static void inbox_setup_audit_envelope_expect_caller_refused(ctest_t *test, uint8_t caller, uint32_t person) {
    inbox_setup_audit_envelope_spec expected = {.caller = caller, .tool = 11,
        .outcome = MAIL_INBOX_AUDIT_REFUSED, .person = person, .args_json = "{}",
        .want_text = "Refused: caller not permitted.\n"};
    inbox_setup_audit_envelope_check(test, &expected);
}

static void inbox_setup_audit_envelope_expect_invalid_step(ctest_t *test, const call_request *request) {
    uint64_t before = inbox_setup_audit_state_digest();
    CHECK_EQ_I64(test, inbox_setup_audit_step_call(&inbox_setup_audit_envelope_bench, request, "{}", false),
                 EVTEST_INVALID);
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_viewed_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), before);
}

static void inbox_setup_audit_envelope_expect_silent_step(ctest_t *test, const call_request *request, bool stored) {
    call_reply fixed;
    uint64_t before = inbox_setup_audit_state_digest();
    CHECK_EQ_I64(test, inbox_setup_audit_step_call(&inbox_setup_audit_envelope_bench, request, "{}", stored),
                 EVTEST_OK);
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_viewed_count(), 0);
    CHECK(test, !inbox_setup_bench_last_reply(&fixed, inbox_setup_audit_envelope_reply,
                                              sizeof inbox_setup_audit_envelope_reply));
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), before);
}

static call_request inbox_setup_audit_envelope_request(uint16_t tool) {
    call_request request = {.ticket = {.conn = 9U, .person = 1U, .tool = tool, .caller = CALL_CALLER_PERSON},
                            .starts = 1U, .address = {.system = 8U, .slot = 1U}, .args_bytes = 2U};
    return request;
}

static void inbox_setup_audit_t_envelope_catalog_invalid_values_rejected(ctest_t *test) {
    call_request request;
    CHECK(test, inbox_setup_audit_envelope_seed());
    request = inbox_setup_audit_envelope_request(11U);
    request.ticket.reserved = 1U;
    inbox_setup_audit_envelope_expect_invalid_step(test, &request);
    request = inbox_setup_audit_envelope_request(11U);
    request.ticket.caller = 0U;
    inbox_setup_audit_envelope_expect_invalid_step(test, &request);
    request = inbox_setup_audit_envelope_request(11U);
    request.ticket.caller = 6U;
    inbox_setup_audit_envelope_expect_invalid_step(test, &request);
    request = inbox_setup_audit_envelope_request(160U);
    inbox_setup_audit_envelope_expect_invalid_step(test, &request);
    request = inbox_setup_audit_envelope_request(11U);
    request.address.system = 0U;
    inbox_setup_audit_envelope_expect_invalid_step(test, &request);
    request = inbox_setup_audit_envelope_request(11U);
    request.address.system = 17U;
    inbox_setup_audit_envelope_expect_invalid_step(test, &request);
    request = inbox_setup_audit_envelope_request(11U);
    request.address.slot = 0U;
    inbox_setup_audit_envelope_expect_invalid_step(test, &request);
    request = inbox_setup_audit_envelope_request(11U);
    request.address.slot = 6U;
    inbox_setup_audit_envelope_expect_invalid_step(test, &request);
}

static void inbox_setup_audit_t_envelope_workers_silently_dropped(ctest_t *test) {
    call_request request = inbox_setup_audit_envelope_request(11U);
    CHECK(test, inbox_setup_audit_envelope_seed());
    for (uint8_t caller = 4U; caller <= 5U; caller++) {
        request.ticket.caller = caller;
        inbox_setup_audit_envelope_expect_silent_step(test, &request, false);
        inbox_setup_audit_envelope_expect_silent_step(test, &request, true);
    }
}

static void inbox_setup_audit_t_envelope_stored_ticket_bounds_silently_dropped(ctest_t *test) {
    call_request request;
    CHECK(test, inbox_setup_audit_envelope_seed());
    request = inbox_setup_audit_envelope_request(160U);
    inbox_setup_audit_envelope_expect_silent_step(test, &request, true);
    request = inbox_setup_audit_envelope_request(11U);
    request.ticket.caller = 0U;
    inbox_setup_audit_envelope_expect_silent_step(test, &request, true);
    request = inbox_setup_audit_envelope_request(11U);
    request.ticket.caller = 4U;
    inbox_setup_audit_envelope_expect_silent_step(test, &request, true);
    request = inbox_setup_audit_envelope_request(11U);
    request.address.system = 0U;
    inbox_setup_audit_envelope_expect_silent_step(test, &request, true);
    request = inbox_setup_audit_envelope_request(11U);
    request.address.system = 17U;
    inbox_setup_audit_envelope_expect_silent_step(test, &request, true);
}

static void inbox_setup_audit_t_envelope_wrong_address_silently_dropped(ctest_t *test) {
    call_request request;
    CHECK(test, inbox_setup_audit_envelope_seed());
    request = inbox_setup_audit_envelope_request(11U);
    request.address.system = 7U;
    inbox_setup_audit_envelope_expect_silent_step(test, &request, false);
    request = inbox_setup_audit_envelope_request(11U);
    request.address.slot = 2U;
    inbox_setup_audit_envelope_expect_silent_step(test, &request, false);
}

static void inbox_setup_audit_t_envelope_tool_outside_range_ignored(ctest_t *test) {
    inbox_setup_call_spec call = {.caller = 1, .person = 1, .tool = 159U, .args_json = "{}"};
    call_reply fixed;
    uint64_t before;
    CHECK(test, inbox_setup_audit_envelope_seed());
    before = inbox_setup_audit_state_digest();
    CHECK(test, inbox_setup_bench_call(&inbox_setup_audit_envelope_bench, &call));
    CHECK_EQ_U64(test, inbox_setup_audit_output_total(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_viewed_count(), 0);
    CHECK(test, !inbox_setup_bench_last_reply(&fixed, inbox_setup_audit_envelope_reply,
                                              sizeof inbox_setup_audit_envelope_reply));
    CHECK_EQ_U64(test, inbox_setup_audit_state_digest(), before);
}

static void inbox_setup_audit_t_envelope_malformed_json_refused(ctest_t *test) {
    static const char *const inputs[] = {"", "[]", "null", "{", "{\"channel\":1,}", "123"};
    CHECK(test, inbox_setup_audit_envelope_seed());
    for (size_t index = 0; index < sizeof inputs / sizeof inputs[0]; index++) {
        inbox_setup_audit_envelope_expect_invalid(test, 11U, inputs[index],
                                                  "Invalid: malformed JSON arguments.\n");
    }
}

static void inbox_setup_audit_t_keys_unknown_argument_refused_every_tool(ctest_t *test) {
    CHECK(test, inbox_setup_audit_envelope_seed());
    for (uint16_t tool = 11U; tool <= 16U; tool++) {
        inbox_setup_audit_envelope_expect_invalid(test, tool, "{\"bogus\":1}",
                                                  "Invalid: unknown or duplicate argument.\n");
    }
}

static void inbox_setup_audit_t_owner_gate_caller_not_permitted(ctest_t *test) {
    CHECK(test, inbox_setup_audit_envelope_seed());
    inbox_setup_audit_envelope_expect_caller_refused(test, CALL_CALLER_READER, 1U);
    inbox_setup_audit_envelope_expect_caller_refused(test, CALL_CALLER_LOGGED, 1U);
    inbox_setup_audit_envelope_expect_caller_refused(test, CALL_CALLER_PERSON, 0U);
    inbox_setup_audit_envelope_expect_caller_refused(test, CALL_CALLER_PERSON, 5U);
    inbox_setup_audit_envelope_expect_caller_refused(test, CALL_CALLER_PERSON, 129U);
    inbox_setup_audit_envelope_expect_caller_refused(test, CALL_CALLER_PERSON, 3U);
    CHECK(test, inbox_setup_bench_remove_person(&inbox_setup_audit_envelope_bench, 1U));
    inbox_setup_audit_envelope_expect_caller_refused(test, CALL_CALLER_PERSON, 1U);
}

static void inbox_setup_audit_t_owner_gate_staff_refused_every_tool(ctest_t *test) {
    CHECK(test, inbox_setup_audit_envelope_seed());
    for (uint16_t tool = 11U; tool <= 16U; tool++) {
        inbox_setup_audit_envelope_spec expected = {.caller = 1, .tool = tool,
            .outcome = MAIL_INBOX_AUDIT_REFUSED, .person = 2, .args_json = "{}",
            .want_text = "Refused: owner access is required.\n"};
        inbox_setup_audit_envelope_check(test, &expected);
    }
}

CTEST_SUITE("inbox_setup_audit_envelope",
            {"envelope_catalog_invalid_values_rejected", inbox_setup_audit_t_envelope_catalog_invalid_values_rejected},
            {"envelope_workers_silently_dropped", inbox_setup_audit_t_envelope_workers_silently_dropped},
            {"envelope_stored_ticket_bounds_silently_dropped", inbox_setup_audit_t_envelope_stored_ticket_bounds_silently_dropped},
            {"envelope_wrong_address_silently_dropped", inbox_setup_audit_t_envelope_wrong_address_silently_dropped},
            {"envelope_tool_outside_range_ignored", inbox_setup_audit_t_envelope_tool_outside_range_ignored},
            {"envelope_malformed_json_refused", inbox_setup_audit_t_envelope_malformed_json_refused},
            {"keys_unknown_argument_refused_every_tool", inbox_setup_audit_t_keys_unknown_argument_refused_every_tool},
            {"owner_gate_caller_not_permitted", inbox_setup_audit_t_owner_gate_caller_not_permitted},
            {"owner_gate_staff_refused_every_tool", inbox_setup_audit_t_owner_gate_staff_refused_every_tool})
