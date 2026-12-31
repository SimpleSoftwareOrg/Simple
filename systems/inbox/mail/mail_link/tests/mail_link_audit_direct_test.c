#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/mail_link/tests/mail_link_bench.h"

enum {
    MAIL_LINK_AUDIT_DIRECT_BUFFER = 4096,
    MAIL_LINK_AUDIT_DIRECT_EVENTS = 8
};

static mail_link_bench mail_link_audit_direct_bench;
static char mail_link_audit_direct_json[512];
static mail_link_scratch mail_link_audit_direct_scratch;
static unsigned char mail_link_audit_direct_bytes[MAIL_LINK_AUDIT_DIRECT_BUFFER];
static uint16_t mail_link_audit_direct_kinds[MAIL_LINK_AUDIT_DIRECT_EVENTS];
static uint32_t mail_link_audit_direct_offsets[MAIL_LINK_AUDIT_DIRECT_EVENTS];
static uint32_t mail_link_audit_direct_lengths[MAIL_LINK_AUDIT_DIRECT_EVENTS];
static uint32_t mail_link_audit_direct_used;
static uint32_t mail_link_audit_direct_count;
static uint16_t mail_link_audit_direct_refuse_kind;
static bool mail_link_audit_direct_refuse_all;
static bool mail_link_audit_direct_scratch_null;
static uint32_t mail_link_audit_direct_scratch_bytes;

static bool mail_link_audit_direct_seed(uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_link_msg_spec msg = {.channel = 1, .msg_tag = 0x11, .thread_tag = 0x21, .out_thread = thread_id};
    if (!mail_link_bench_open(&mail_link_audit_direct_bench)) return false;
    if (!mail_link_bench_seed_owner(&mail_link_audit_direct_bench, "owner-fake@example.invalid")) return false;
    if (!mail_link_bench_add_person(&mail_link_audit_direct_bench, 1, "Owner One", "owner-fake@example.invalid")) {
        return false;
    }
    if (!mail_link_bench_add_person(&mail_link_audit_direct_bench, 2, "Guest Two", "guest-fake@example.invalid")) {
        return false;
    }
    return mail_link_bench_receive(&mail_link_audit_direct_bench, &msg);
}

static void mail_link_audit_direct_link_args(const uint8_t thread_id[MAIL_ID_BYTES], char *out) {
    char hex[33];
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(out, 512, "{\"thread_id\":\"%s\",\"person_id\":2,\"reason\":\"ok\","
                       "\"confirm\":\"link thread %s to person 2\"}", hex, hex);
}

static void mail_link_audit_direct_unlink_args(const uint8_t thread_id[MAIL_ID_BYTES], char *out) {
    char hex[33];
    mail_link_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(out, 512, "{\"thread_id\":\"%s\",\"confirm\":\"unlink thread %s\"}", hex, hex);
}

static void mail_link_audit_direct_reset(void) {
    mail_link_audit_direct_used = 0U;
    mail_link_audit_direct_count = 0U;
    mail_link_audit_direct_refuse_kind = EV_NO_KIND;
    mail_link_audit_direct_refuse_all = false;
    mail_link_audit_direct_scratch_null = false;
    mail_link_audit_direct_scratch_bytes = sizeof mail_link_audit_direct_scratch;
    memset(mail_link_audit_direct_bytes, 0, sizeof mail_link_audit_direct_bytes);
}

static unsigned char *mail_link_audit_direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    uint32_t position = mail_link_audit_direct_used;
    (void)out;
    if (mail_link_audit_direct_refuse_all || kind == mail_link_audit_direct_refuse_kind) return NULL;
    if (mail_link_audit_direct_count >= MAIL_LINK_AUDIT_DIRECT_EVENTS) return NULL;
    if (length > MAIL_LINK_AUDIT_DIRECT_BUFFER - position) return NULL;
    mail_link_audit_direct_kinds[mail_link_audit_direct_count] = kind;
    mail_link_audit_direct_offsets[mail_link_audit_direct_count] = position;
    mail_link_audit_direct_lengths[mail_link_audit_direct_count] = length;
    mail_link_audit_direct_count += 1U;
    mail_link_audit_direct_used = position + length;
    memset(mail_link_audit_direct_bytes + position, 0, length);
    return mail_link_audit_direct_bytes + position;
}

static void mail_link_audit_direct_commit(ev_out *out) {
    (void)out;
}

static void *mail_link_audit_direct_scratch_fn(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = mail_link_audit_direct_scratch_bytes;
    if (mail_link_audit_direct_scratch_null) return NULL;
    return &mail_link_audit_direct_scratch;
}

static const ev_out_ops mail_link_audit_direct_out_ops = {
    .reserve = mail_link_audit_direct_reserve,
    .commit = mail_link_audit_direct_commit,
    .scratch = mail_link_audit_direct_scratch_fn,
};

static ev_out mail_link_audit_direct_out(void) {
    return (ev_out){.ops = &mail_link_audit_direct_out_ops, .host = NULL};
}

static ev_view mail_link_audit_direct_view(const char *args, uint32_t args_bytes, bool drop_roles) {
    static ev_view_read reads[4];
    reads[0] = (ev_view_read){.state = mail_link_bench_messages(), .bytes = sizeof(mail_messages_book)};
    reads[1] = (ev_view_read){.state = drop_roles ? NULL : mail_link_audit_bench_roles(),
                              .bytes = sizeof(inbox_view_roles_book)};
    reads[2] = (ev_view_read){.state = mail_link_audit_bench_access(),
                              .bytes = sizeof(inbox_view_access_book)};
    reads[3] = (ev_view_read){.state = mail_link_bench_audit(), .bytes = sizeof(mail_link_audit_book)};
    return (ev_view){.reads = reads, .slots = NULL, .tail = (const unsigned char *)args,
                     .blob = NULL, .host = NULL, .read_count = 4U, .tail_bytes = args_bytes,
                     .slot_count = 0U, .system = 8U, .base = EV_SCOPE_KINDS, .reserved = 0U};
}

static bool mail_link_audit_direct_request(uint16_t tool, const char *args, call_request *request) {
    size_t length = strlen(args);
    uint32_t bytes = 0;
    if (length > 4096U || request == NULL) return false;
    memcpy(&bytes, &length, sizeof bytes);
    *request = (call_request){.ticket = {.conn = 1U, .person = 1U, .tool = tool,
                                         .caller = CALL_CALLER_PERSON, .reserved = 0U},
                              .starts = 1U, .address = {.system = 8U, .slot = 1U}, .args_bytes = bytes};
    return true;
}

static void mail_link_audit_direct_invoke(const call_request *request, const char *args, bool drop_roles) {
    ev_head head = {.kind = MAIL_CALL_ASKED, .len = sizeof *request, .time_us = 1769940000000000LL};
    ev_view view = mail_link_audit_direct_view(args, request->args_bytes, drop_roles);
    ev_out out = mail_link_audit_direct_out();
    const unsigned char *payload = (const unsigned char *)request;
    mail_link_module.handlers[0].handle(&view, &head, payload, &out);
}

static const unsigned char *mail_link_audit_direct_payload(uint16_t kind, uint32_t *length) {
    for (uint32_t index = 0; index < mail_link_audit_direct_count; index++) {
        if (mail_link_audit_direct_kinds[index] != kind) continue;
        if (length != NULL) *length = mail_link_audit_direct_lengths[index];
        return mail_link_audit_direct_bytes + mail_link_audit_direct_offsets[index];
    }
    if (length != NULL) *length = 0U;
    return NULL;
}

static bool mail_link_audit_direct_has_kind(uint16_t kind) {
    return mail_link_audit_direct_payload(kind, NULL) != NULL;
}

static bool mail_link_audit_direct_has_text(uint16_t kind, const char *text) {
    size_t length = strlen(text);
    uint32_t payload_length = 0;
    const unsigned char *payload = mail_link_audit_direct_payload(kind, &payload_length);
    if (payload == NULL || length > payload_length) return false;
    for (size_t start = 0; start + length <= payload_length; start++) {
        if (memcmp(payload + start, text, length) == 0) return true;
    }
    return false;
}

static bool mail_link_audit_direct_viewed(mail_link_viewed *record) {
    uint32_t length = 0;
    const unsigned char *payload = mail_link_audit_direct_payload(MAIL_LINK_VIEWED, &length);
    if (payload == NULL || length < sizeof *record) return false;
    memcpy(record, payload, sizeof *record);
    return true;
}

static void mail_link_audit_direct_expect_state_error(ctest_t *test, const char *text) {
    mail_link_viewed viewed;
    CHECK(test, mail_link_audit_direct_has_text(MAIL_CALL_REPLY, text));
    CHECK(test, mail_link_audit_direct_viewed(&viewed));
    CHECK_EQ_U64(test, viewed.outcome, 4);
    CHECK(test, !mail_link_audit_direct_has_kind(MAIL_THREAD_LINKED));
    CHECK(test, !mail_link_audit_direct_has_kind(MAIL_THREAD_UNLINKED));
}

static void mail_link_audit_direct_drops_when_roles_missing(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    mail_link_audit_direct_reset();
    mail_link_audit_direct_invoke(&request, "{}", true);
    mail_link_audit_direct_expect_state_error(test,
        "Error: inbox link state unavailable.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_when_scratch_small(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    mail_link_audit_direct_reset();
    mail_link_audit_direct_scratch_bytes = 1U;
    mail_link_audit_direct_invoke(&request, "{}", false);
    mail_link_audit_direct_expect_state_error(test,
        "Error: inbox link state unavailable.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_when_scratch_null(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    mail_link_audit_direct_reset();
    mail_link_audit_direct_scratch_null = true;
    mail_link_audit_direct_invoke(&request, "{}", false);
    mail_link_audit_direct_expect_state_error(test,
        "Error: inbox link state unavailable.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_when_tail_null(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    mail_link_audit_direct_reset();
    mail_link_audit_direct_invoke(&request, NULL, false);
    mail_link_audit_direct_expect_state_error(test,
        "Invalid: malformed JSON arguments.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_refuses_emit_link_failure(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    mail_link_audit_direct_link_args(thread_id, mail_link_audit_direct_json);
    CHECK(test, mail_link_audit_direct_request(17U, mail_link_audit_direct_json, &request));
    mail_link_audit_direct_reset();
    mail_link_audit_direct_refuse_kind = MAIL_THREAD_LINKED;
    mail_link_audit_direct_invoke(&request, mail_link_audit_direct_json, false);
    mail_link_audit_direct_expect_state_error(test, "Error: failed to emit link.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_refuses_emit_unlink_failure(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    mail_link_audit_direct_link_args(thread_id, mail_link_audit_direct_json);
    CHECK(test, mail_link_bench_call(&mail_link_audit_direct_bench,
        &(mail_link_call_spec){.caller = 1U, .person = 1U, .tool = 17U,
                               .args_json = mail_link_audit_direct_json}));
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
    mail_link_audit_direct_unlink_args(thread_id, mail_link_audit_direct_json);
    CHECK(test, mail_link_audit_direct_request(18U, mail_link_audit_direct_json, &request));
    mail_link_audit_direct_reset();
    mail_link_audit_direct_refuse_kind = MAIL_THREAD_UNLINKED;
    mail_link_audit_direct_invoke(&request, mail_link_audit_direct_json, false);
    mail_link_audit_direct_expect_state_error(test, "Error: failed to emit unlink.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 2);
}

static void mail_link_audit_direct_drops_reply_when_reply_reserve_fails(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    mail_link_audit_direct_link_args(thread_id, mail_link_audit_direct_json);
    CHECK(test, mail_link_audit_direct_request(17U, mail_link_audit_direct_json, &request));
    mail_link_audit_direct_reset();
    mail_link_audit_direct_refuse_kind = MAIL_CALL_REPLY;
    mail_link_audit_direct_invoke(&request, mail_link_audit_direct_json, false);
    CHECK(test, mail_link_audit_direct_has_kind(MAIL_THREAD_LINKED));
    CHECK(test, mail_link_audit_direct_has_kind(MAIL_LINK_VIEWED));
    CHECK(test, !mail_link_audit_direct_has_kind(MAIL_CALL_REPLY));
}


static void mail_link_audit_direct_expect_no_events(ctest_t *test, const call_request *request) {
    mail_link_audit_direct_reset();
    mail_link_audit_direct_invoke(request, "{}", false);
    CHECK_EQ_U64(test, mail_link_audit_direct_count, 0);
}

static void mail_link_audit_direct_drops_ticket_caller_zero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.ticket.caller = 0U;
    mail_link_audit_direct_expect_no_events(test, &request);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_ticket_caller_above_logged(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.ticket.caller = 4U;
    mail_link_audit_direct_expect_no_events(test, &request);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_ticket_tool_above_max(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.ticket.tool = 160U;
    mail_link_audit_direct_expect_no_events(test, &request);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_ticket_reserved_nonzero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.ticket.reserved = 1U;
    mail_link_audit_direct_expect_no_events(test, &request);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_ticket_args_bytes_above_max(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.args_bytes = 65473U;
    mail_link_audit_direct_expect_no_events(test, &request);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_address_system_zero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.address.system = 0U;
    mail_link_audit_direct_expect_no_events(test, &request);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_address_system_above_max(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.address.system = 17U;
    mail_link_audit_direct_expect_no_events(test, &request);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_address_other_system(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.address.system = 9U;
    mail_link_audit_direct_expect_no_events(test, &request);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_address_slot_zero(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.address.slot = 0U;
    mail_link_audit_direct_expect_no_events(test, &request);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_drops_address_other_slot(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.address.slot = 2U;
    mail_link_audit_direct_expect_no_events(test, &request);
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

static void mail_link_audit_direct_refuses_mismatched_args_length(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_request request;
    ev_head head = {.kind = MAIL_CALL_ASKED, .len = sizeof request, .time_us = 1769940000000000LL};
    ev_out out = mail_link_audit_direct_out();
    ev_view view;
    CHECK(test, mail_link_audit_direct_seed(thread_id));
    CHECK(test, mail_link_audit_direct_request(17U, "{}", &request));
    request.args_bytes = 3U;
    view = mail_link_audit_direct_view("{}", 2U, false);
    mail_link_audit_direct_reset();
    mail_link_module.handlers[0].handle(&view, &head, (const unsigned char *)&request, &out);
    mail_link_audit_direct_expect_state_error(test, "Invalid: malformed JSON arguments.\n");
    CHECK_EQ_U64(test, mail_messages_thread_person(mail_link_bench_messages(), thread_id), 0);
}

CTEST_SUITE("mail_link_audit_direct",
            {"drops_when_roles_missing", mail_link_audit_direct_drops_when_roles_missing},
            {"drops_when_scratch_small", mail_link_audit_direct_drops_when_scratch_small},
            {"drops_when_scratch_null", mail_link_audit_direct_drops_when_scratch_null},
            {"drops_when_tail_null", mail_link_audit_direct_drops_when_tail_null},
            {"refuses_emit_link_failure", mail_link_audit_direct_refuses_emit_link_failure},
            {"refuses_emit_unlink_failure", mail_link_audit_direct_refuses_emit_unlink_failure},
            {"drops_ticket_caller_zero", mail_link_audit_direct_drops_ticket_caller_zero},
            {"drops_ticket_caller_above_logged", mail_link_audit_direct_drops_ticket_caller_above_logged},
            {"drops_ticket_tool_above_max", mail_link_audit_direct_drops_ticket_tool_above_max},
            {"drops_ticket_reserved_nonzero", mail_link_audit_direct_drops_ticket_reserved_nonzero},
            {"drops_ticket_args_bytes_above_max", mail_link_audit_direct_drops_ticket_args_bytes_above_max},
            {"drops_address_system_zero", mail_link_audit_direct_drops_address_system_zero},
            {"drops_address_system_above_max", mail_link_audit_direct_drops_address_system_above_max},
            {"drops_address_other_system", mail_link_audit_direct_drops_address_other_system},
            {"drops_address_slot_zero", mail_link_audit_direct_drops_address_slot_zero},
            {"drops_address_other_slot", mail_link_audit_direct_drops_address_other_slot},
            {"refuses_mismatched_args_length", mail_link_audit_direct_refuses_mismatched_args_length},
            {"drops_reply_when_reply_reserve_fails",
             mail_link_audit_direct_drops_reply_when_reply_reserve_fails})
