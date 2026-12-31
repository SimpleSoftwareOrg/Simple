#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

static sources_setup_bench sources_setup_audit_envelope_bench;
static char sources_setup_audit_envelope_text[1024];

static call_request sources_setup_audit_envelope_request(uint16_t tool) {
    return (call_request){.ticket = {.conn = 1U, .person = 1U, .tool = tool, .caller = 1U},
                          .starts = 1U, .address = {.system = 8U, .slot = 2U}, .args_bytes = 2U};
}

static void sources_setup_audit_envelope_layout_rejected(ctest_t *test, const call_request *request,
                                                          const char *tail, uint32_t tail_bytes) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_envelope_bench));
    CHECK(test, sources_setup_audit_save(&sources_setup_audit_envelope_bench));
    CHECK(test, !sources_setup_audit_raw_call(&sources_setup_audit_envelope_bench, request, tail, tail_bytes));
    CHECK_EQ_U64(test, evtest_output_count(&sources_setup_audit_envelope_bench.kit.bench), 0U);
    CHECK(test, sources_setup_audit_unchanged(&sources_setup_audit_envelope_bench));
}

static void sources_setup_audit_envelope_silent_setup(ctest_t *test, const call_request *request,
                                                      const char *tail, uint32_t tail_bytes) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_envelope_bench));
    CHECK(test, sources_setup_audit_save(&sources_setup_audit_envelope_bench));
    CHECK(test, sources_setup_audit_raw_call(&sources_setup_audit_envelope_bench, request, tail, tail_bytes));
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&sources_setup_audit_envelope_bench,
                                                      SOURCES_SETUP_VIEWED), 0U);
    CHECK(test, sources_setup_audit_unchanged(&sources_setup_audit_envelope_bench));
}

static void sources_setup_audit_t_ticket_tool_above_max_layout_rejected(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(160U);
    sources_setup_audit_envelope_layout_rejected(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_ticket_tool_above_range_silent_setup(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(159U);
    sources_setup_audit_envelope_silent_setup(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_ticket_reserved_nonzero_layout_rejected(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(3U);
    request.ticket.reserved = 1U;
    sources_setup_audit_envelope_layout_rejected(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_ticket_caller_zero_layout_rejected(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(3U);
    request.ticket.caller = 0U;
    sources_setup_audit_envelope_layout_rejected(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_ticket_caller_six_layout_rejected(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(3U);
    request.ticket.caller = 6U;
    sources_setup_audit_envelope_layout_rejected(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_ticket_workers_silent_setup(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(3U);
    request.ticket.caller = 4U;
    sources_setup_audit_envelope_silent_setup(test, &request, "{}", 2U);
    request.ticket.caller = 5U;
    sources_setup_audit_envelope_silent_setup(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_args_bytes_above_max_layout_rejected(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(3U);
    request.args_bytes = 65473U;
    sources_setup_audit_envelope_layout_rejected(test, &request, "{}", 0U);
}

static void sources_setup_audit_t_address_system_zero_layout_rejected(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(3U);
    request.address.system = 0U;
    sources_setup_audit_envelope_layout_rejected(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_address_system_above_max_layout_rejected(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(3U);
    request.address.system = 17U;
    sources_setup_audit_envelope_layout_rejected(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_address_system_other_silent_setup(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(3U);
    request.address.system = 7U;
    sources_setup_audit_envelope_silent_setup(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_address_slot_wrong_silent_setup(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(3U);
    request.address.slot = 1U;
    sources_setup_audit_envelope_silent_setup(test, &request, "{}", 2U);
    request.address.slot = 3U;
    sources_setup_audit_envelope_silent_setup(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_args_bytes_mismatch_layout_rejected(ctest_t *test) {
    call_request request = sources_setup_audit_envelope_request(3U);
    request.args_bytes = 3U;
    sources_setup_audit_envelope_layout_rejected(test, &request, "{}", 2U);
}

static void sources_setup_audit_t_malformed_json_refused(ctest_t *test) {
    static const char *const inputs[] = {
        "", "{", "[]", "null", "\"text\"", "{\"source\":\"telegram\",\"source\":\"reviews\"}"};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_envelope_bench));
    for (uint32_t index = 0; index < sizeof inputs / sizeof inputs[0]; index++) {
        sources_setup_audit_case spec = {.tool = 3U, .outcome = 4U,
                                         .args = inputs[index], .reply = "Invalid: malformed JSON arguments.\n"};
        CHECK(test, sources_setup_audit_refuse(test, &sources_setup_audit_envelope_bench, &spec));
    }
}

static void sources_setup_audit_t_service_caller_refused(ctest_t *test) {
    static const sources_setup_audit_actor actors[] = {{.caller = 2U, .person = 1U},
                                                       {.caller = 3U, .person = 1U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_envelope_bench));
    for (uint32_t index = 0; index < sizeof actors / sizeof actors[0]; index++) {
        call_reply fixed;
        sources_setup_viewed viewed;
        CHECK(test, sources_setup_audit_save(&sources_setup_audit_envelope_bench));
        CHECK(test, sources_setup_audit_call_as(&sources_setup_audit_envelope_bench, &actors[index], 2U, "{}"));
        CHECK(test, sources_setup_audit_last_reply(&sources_setup_audit_envelope_bench, &fixed,
                                                   sources_setup_audit_envelope_text,
                                                   sizeof sources_setup_audit_envelope_text));
        CHECK_EQ_STR(test, sources_setup_audit_envelope_text, "Refused: caller not permitted.\n");
        CHECK(test, sources_setup_audit_last_viewed(&sources_setup_audit_envelope_bench, &viewed));
        CHECK_EQ_U64(test, viewed.outcome, 2U);
        CHECK_EQ_U64(test, viewed.caller, actors[index].caller);
        CHECK(test, sources_setup_audit_only_reply_viewed(&sources_setup_audit_envelope_bench));
        CHECK(test, sources_setup_audit_unchanged(&sources_setup_audit_envelope_bench));
    }
}

static void sources_setup_audit_t_zero_and_absent_person_refused(ctest_t *test) {
    static const uint32_t people[] = {0U, 4U};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_envelope_bench));
    for (uint32_t index = 0; index < sizeof people / sizeof people[0]; index++) {
        sources_setup_audit_actor actor = {.caller = 1U, .person = people[index]};
        call_reply fixed;
        sources_setup_viewed viewed;
        CHECK(test, sources_setup_audit_save(&sources_setup_audit_envelope_bench));
        CHECK(test, sources_setup_audit_call_as(&sources_setup_audit_envelope_bench, &actor, 2U, "{}"));
        CHECK(test, sources_setup_audit_last_reply(&sources_setup_audit_envelope_bench, &fixed,
                                                   sources_setup_audit_envelope_text,
                                                   sizeof sources_setup_audit_envelope_text));
        CHECK_EQ_STR(test, sources_setup_audit_envelope_text, "Refused: caller not permitted.\n");
        CHECK(test, sources_setup_audit_last_viewed(&sources_setup_audit_envelope_bench, &viewed));
        CHECK_EQ_U64(test, viewed.person, people[index]);
        CHECK(test, sources_setup_audit_unchanged(&sources_setup_audit_envelope_bench));
    }
}

typedef struct sources_setup_audit_envelope_sink {
    unsigned char buffer[512];
    uint32_t used;
    uint32_t pending_offset;
    uint32_t pending_len;
    uint16_t pending_kind;
    uint8_t pending_active;
    uint8_t reply_error;
    uint32_t replies;
    uint32_t viewed;
    char reply[128];
} sources_setup_audit_envelope_sink;

static sources_setup_audit_envelope_sink sources_setup_audit_envelope_output;

static unsigned char *sources_setup_audit_envelope_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    if (len > sizeof sources_setup_audit_envelope_output.buffer - sources_setup_audit_envelope_output.used) {
        return NULL;
    }
    sources_setup_audit_envelope_output.pending_offset = sources_setup_audit_envelope_output.used;
    sources_setup_audit_envelope_output.pending_len = len;
    sources_setup_audit_envelope_output.pending_kind = kind;
    sources_setup_audit_envelope_output.pending_active = 1U;
    sources_setup_audit_envelope_output.used += len;
    return sources_setup_audit_envelope_output.buffer + sources_setup_audit_envelope_output.pending_offset;
}

static void sources_setup_audit_envelope_commit(ev_out *out) {
    call_reply fixed;
    uint32_t text_bytes = 0;
    (void)out;
    if (sources_setup_audit_envelope_output.pending_kind == SOURCES_SETUP_VIEWED) {
        sources_setup_audit_envelope_output.viewed += 1U;
    }
    if (sources_setup_audit_envelope_output.pending_kind == SOURCES_CALL_REPLY) {
        memcpy(&fixed, sources_setup_audit_envelope_output.buffer +
                        sources_setup_audit_envelope_output.pending_offset, sizeof fixed);
        sources_setup_audit_envelope_output.replies += 1U;
        sources_setup_audit_envelope_output.reply_error = fixed.is_error;
        if (fixed.bytes > 6U) text_bytes = fixed.bytes - 6U;
        if (text_bytes >= sizeof sources_setup_audit_envelope_output.reply) {
            text_bytes = (uint32_t)sizeof sources_setup_audit_envelope_output.reply - 1U;
        }
        if (text_bytes > 0U) {
            memcpy(sources_setup_audit_envelope_output.reply,
                   sources_setup_audit_envelope_output.buffer +
                       sources_setup_audit_envelope_output.pending_offset + sizeof fixed + 6U, text_bytes);
        }
        sources_setup_audit_envelope_output.reply[text_bytes] = '\0';
    }
    sources_setup_audit_envelope_output.pending_kind = 0U;
}

static void *sources_setup_audit_envelope_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0U;
    return NULL;
}

static const ev_out_ops sources_setup_audit_envelope_out_ops = {
    .reserve = sources_setup_audit_envelope_reserve,
    .commit = sources_setup_audit_envelope_commit,
    .scratch = sources_setup_audit_envelope_scratch,
};

static void sources_setup_audit_t_state_unavailable_error(ctest_t *test) {
    static unsigned char payload[sizeof(call_request)];
    const ev_handler *handler = &sources_setup_module.handlers[0];
    call_request request = sources_setup_audit_envelope_request(3U);
    ev_head head = {.len = sizeof request, .kind = SOURCES_CALL_ASKED,
                    .time_us = (int64_t)SOURCES_SETUP_BENCH_START_S * 1000000LL};
    ev_view view = {.system = 8U, .base = SOURCES_SCOPE * EV_SCOPE_KINDS};
    ev_out out = {.ops = &sources_setup_audit_envelope_out_ops};
    memset(&sources_setup_audit_envelope_output, 0, sizeof sources_setup_audit_envelope_output);
    request.args_bytes = 0U;
    memcpy(payload, &request, sizeof request);
    CHECK(test, handler->kind == SOURCES_CALL_ASKED);
    handler->handle(&view, &head, payload, &out);
    CHECK_EQ_U64(test, sources_setup_audit_envelope_output.replies, 1U);
    CHECK_EQ_U64(test, sources_setup_audit_envelope_output.viewed, 1U);
    CHECK_EQ_U64(test, sources_setup_audit_envelope_output.reply_error, 1U);
    CHECK_EQ_STR(test, sources_setup_audit_envelope_output.reply,
                 "Error: sources setup state unavailable.\n");
}

CTEST_SUITE("sources_setup_audit_envelope",
            {"ticket_tool_above_max_layout_rejected", sources_setup_audit_t_ticket_tool_above_max_layout_rejected},
            {"ticket_tool_above_range_silent_setup", sources_setup_audit_t_ticket_tool_above_range_silent_setup},
            {"ticket_reserved_nonzero_layout_rejected", sources_setup_audit_t_ticket_reserved_nonzero_layout_rejected},
            {"ticket_caller_zero_layout_rejected", sources_setup_audit_t_ticket_caller_zero_layout_rejected},
            {"ticket_caller_six_layout_rejected", sources_setup_audit_t_ticket_caller_six_layout_rejected},
            {"ticket_workers_silent_setup", sources_setup_audit_t_ticket_workers_silent_setup},
            {"args_bytes_above_max_layout_rejected", sources_setup_audit_t_args_bytes_above_max_layout_rejected},
            {"address_system_zero_layout_rejected", sources_setup_audit_t_address_system_zero_layout_rejected},
            {"address_system_above_max_layout_rejected", sources_setup_audit_t_address_system_above_max_layout_rejected},
            {"address_system_other_silent_setup", sources_setup_audit_t_address_system_other_silent_setup},
            {"address_slot_wrong_silent_setup", sources_setup_audit_t_address_slot_wrong_silent_setup},
            {"args_bytes_mismatch_layout_rejected", sources_setup_audit_t_args_bytes_mismatch_layout_rejected},
            {"malformed_json_refused", sources_setup_audit_t_malformed_json_refused},
            {"service_caller_refused", sources_setup_audit_t_service_caller_refused},
            {"zero_and_absent_person_refused", sources_setup_audit_t_zero_and_absent_person_refused},
            {"state_unavailable_error", sources_setup_audit_t_state_unavailable_error})
