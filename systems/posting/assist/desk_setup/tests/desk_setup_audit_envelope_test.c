#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

typedef struct desk_setup_audit_envelope_flags {
    bool allow_reserve;
    bool scratch_null;
    uint8_t pad[2];
    uint32_t scratch_bytes;
} desk_setup_audit_envelope_flags;

typedef struct desk_setup_audit_envelope_out_state {
    uint32_t reserve_calls;
    uint32_t commit_calls;
    uint32_t event_count;
    uint32_t used;
    uint32_t pending_offset;
    uint32_t pending_len;
    uint16_t pending_kind;
    bool pending;
    desk_setup_audit_envelope_flags flags;
    uint16_t kinds[4];
    uint32_t lenses[4];
    uint32_t offsets[4];
    unsigned char data[512];
} desk_setup_audit_envelope_out_state;

typedef struct desk_setup_audit_envelope_expect {
    uint8_t outcome;
    uint8_t reason;
    uint16_t action;
    uint8_t setting;
    uint8_t pad[3];
} desk_setup_audit_envelope_expect;

static desk_setup_bench desk_setup_audit_envelope_bench;
static desk_setup_audit_envelope_out_state desk_setup_audit_envelope_out;
static ev_view_read desk_setup_audit_envelope_reads[3];
static desk_setup_scratch desk_setup_audit_envelope_scratch_area;
static unsigned char desk_setup_audit_envelope_request_bytes[sizeof(call_request)];
static const unsigned char desk_setup_audit_envelope_json[2] = {0x7Bu, 0x7Du};
static unsigned char desk_setup_audit_envelope_args[256];

static unsigned char *desk_setup_audit_envelope_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    desk_setup_audit_envelope_out.reserve_calls += 1u;
    if (!desk_setup_audit_envelope_out.flags.allow_reserve) return NULL;
    if (desk_setup_audit_envelope_out.event_count >= 4u) return NULL;
    if (desk_setup_audit_envelope_out.used > sizeof desk_setup_audit_envelope_out.data) return NULL;
    if (len > sizeof desk_setup_audit_envelope_out.data - desk_setup_audit_envelope_out.used) return NULL;
    desk_setup_audit_envelope_out.pending = true;
    desk_setup_audit_envelope_out.pending_kind = kind;
    desk_setup_audit_envelope_out.pending_len = len;
    desk_setup_audit_envelope_out.pending_offset = desk_setup_audit_envelope_out.used;
    desk_setup_audit_envelope_out.used += len;
    return desk_setup_audit_envelope_out.data + desk_setup_audit_envelope_out.pending_offset;
}

static void desk_setup_audit_envelope_commit(ev_out *out) {
    uint32_t slot;
    (void)out;
    desk_setup_audit_envelope_out.commit_calls += 1u;
    if (!desk_setup_audit_envelope_out.pending) return;
    slot = desk_setup_audit_envelope_out.event_count;
    if (slot < 4u) {
        desk_setup_audit_envelope_out.kinds[slot] = desk_setup_audit_envelope_out.pending_kind;
        desk_setup_audit_envelope_out.lenses[slot] = desk_setup_audit_envelope_out.pending_len;
        desk_setup_audit_envelope_out.offsets[slot] = desk_setup_audit_envelope_out.pending_offset;
        desk_setup_audit_envelope_out.event_count = slot + 1u;
    }
    desk_setup_audit_envelope_out.pending = false;
}

static void *desk_setup_audit_envelope_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = desk_setup_audit_envelope_out.flags.scratch_bytes;
    if (desk_setup_audit_envelope_out.flags.scratch_null) return NULL;
    return &desk_setup_audit_envelope_scratch_area;
}

static void desk_setup_audit_envelope_out_reset(void) {
    memset(&desk_setup_audit_envelope_out, 0, sizeof desk_setup_audit_envelope_out);
    desk_setup_audit_envelope_out.flags.allow_reserve = true;
    desk_setup_audit_envelope_out.flags.scratch_bytes = sizeof desk_setup_audit_envelope_scratch_area;
}

static ev_view desk_setup_audit_envelope_view(const unsigned char *tail, uint32_t tail_bytes) {
    desk_setup_audit_envelope_reads[0] = (ev_view_read){
        .state = desk_setup_bench_owners(), .bytes = sizeof(desk_setup_state)};
    desk_setup_audit_envelope_reads[1] = (ev_view_read){
        .state = desk_setup_bench_ask_state(), .bytes = sizeof(desk_ask_state)};
    desk_setup_audit_envelope_reads[2] = (ev_view_read){
        .state = desk_setup_bench_jobs(), .bytes = sizeof(desk_jobs_state)};
    return (ev_view){.reads = desk_setup_audit_envelope_reads, .slots = NULL, .tail = tail,
                     .blob = NULL, .host = NULL, .read_count = 3u, .tail_bytes = tail_bytes,
                     .slot_count = 0u, .system = 7u, .base = 16384u, .reserved = 0u};
}

static call_request desk_setup_audit_envelope_request(uint16_t tool, const char *args) {
    size_t length = args != NULL ? strlen(args) : 0u;
    uint32_t bytes = 0u;
    memcpy(&bytes, &length, sizeof bytes);
    return (call_request){.ticket = {.conn = 33u, .person = 1u, .tool = tool, .caller = 1u, .reserved = 0u},
                          .starts = 100u, .address = {.system = 7u, .slot = 4u}, .args_bytes = bytes};
}

static void desk_setup_audit_envelope_call_raw(const ev_view *view, const ev_head *head,
                                               const call_request *req, ev_out *out) {
    memcpy(desk_setup_audit_envelope_request_bytes, req, sizeof *req);
    desk_setup_module.handlers[0].handle(view, head, desk_setup_audit_envelope_request_bytes, out);
}

static void desk_setup_audit_envelope_invoke(const ev_view *view, const call_request *req) {
    ev_out out = {.reserve = desk_setup_audit_envelope_reserve,
                  .commit = desk_setup_audit_envelope_commit,
                  .scratch = desk_setup_audit_envelope_scratch, .host = NULL};
    ev_head head = {.kind = ASSIST_CALL_ASKED, .len = 32u, .time_us = 100};
    desk_setup_audit_envelope_call_raw(view, &head, req, &out);
}

static bool desk_setup_audit_envelope_get_audit(assist_setup_audited *out) {
    uint32_t index;
    for (index = 0u; index < desk_setup_audit_envelope_out.event_count; index++) {
        if (desk_setup_audit_envelope_out.kinds[index] == ASSIST_SETUP_AUDITED &&
            desk_setup_audit_envelope_out.lenses[index] == sizeof *out) {
            memcpy(out, desk_setup_audit_envelope_out.data + desk_setup_audit_envelope_out.offsets[index],
                   sizeof *out);
            return true;
        }
    }
    return false;
}

static void desk_setup_audit_envelope_check_two(ctest_t *test, const desk_setup_audit_envelope_expect *spec) {
    assist_setup_audited audit;
    uint32_t index;
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.event_count, 2);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.kinds[0], ASSIST_SETUP_AUDITED);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.kinds[1], ASSIST_CALL_REPLY);
    CHECK(test, desk_setup_audit_envelope_get_audit(&audit));
    CHECK_EQ_U64(test, audit.outcome, spec->outcome);
    CHECK_EQ_U64(test, audit.reason, spec->reason);
    CHECK_EQ_U64(test, audit.action, spec->action);
    CHECK_EQ_U64(test, audit.caller, 1);
    CHECK_EQ_U64(test, audit.person, 1);
    CHECK_EQ_U64(test, audit.setting_kind, spec->setting);
    for (index = 0u; index < 32u; index++) CHECK_EQ_U64(test, audit.value_hash[index], 0);
    CHECK(test, desk_setup_audit_state_same());
}

static void desk_setup_audit_envelope_stored_drop(ctest_t *test, const call_request *req) {
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    CHECK_EQ_I64(test, desk_setup_audit_ask_stored(&desk_setup_audit_envelope_bench, req,
                                                   desk_setup_audit_envelope_json, 2u), EVTEST_OK);
    CHECK_EQ_U64(test, desk_setup_audit_output_total(&desk_setup_audit_envelope_bench), 0);
    CHECK_EQ_U64(test, desk_setup_audit_total(desk_setup_bench_owners()), 0);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_stored_ticket_tool_160_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    req.ticket.tool = 160u;
    desk_setup_audit_envelope_stored_drop(test, &req);
}

static void t_desk_setup_audit_stored_ticket_caller_0_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    req.ticket.caller = 0u;
    desk_setup_audit_envelope_stored_drop(test, &req);
}

static void t_desk_setup_audit_stored_ticket_caller_4_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    req.ticket.caller = 4u;
    desk_setup_audit_envelope_stored_drop(test, &req);
}

static void t_desk_setup_audit_stored_ticket_caller_5_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    req.ticket.caller = 5u;
    desk_setup_audit_envelope_stored_drop(test, &req);
}

static void t_desk_setup_audit_stored_address_system_0_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    req.address.system = 0u;
    desk_setup_audit_envelope_stored_drop(test, &req);
}

static void t_desk_setup_audit_stored_address_system_17_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    req.address.system = 17u;
    desk_setup_audit_envelope_stored_drop(test, &req);
}

static void t_desk_setup_audit_stored_address_system_1_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    req.address.system = 1u;
    desk_setup_audit_envelope_stored_drop(test, &req);
}

static void t_desk_setup_audit_stored_address_slot_3_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    req.address.slot = 3u;
    desk_setup_audit_envelope_stored_drop(test, &req);
}

static void t_desk_setup_audit_direct_ticket_reserved_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    ev_view view;
    req.ticket.reserved = 1u;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    view = desk_setup_audit_envelope_view(desk_setup_audit_envelope_json, 2u);
    desk_setup_audit_envelope_invoke(&view, &req);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.event_count, 0);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.reserve_calls, 0);
    CHECK_EQ_U64(test, desk_setup_audit_total(desk_setup_bench_owners()), 0);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_direct_args_bytes_over_max_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    ev_view view;
    req.args_bytes = 65473u;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    view = desk_setup_audit_envelope_view(desk_setup_audit_envelope_json, 2u);
    desk_setup_audit_envelope_invoke(&view, &req);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.event_count, 0);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.reserve_calls, 0);
    CHECK_EQ_U64(test, desk_setup_audit_total(desk_setup_bench_owners()), 0);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_direct_view_tail_mismatch_refused(ctest_t *test) {
    static const desk_setup_audit_envelope_expect spec = {
        .outcome = 4u, .reason = 3u, .action = 3u, .setting = 1u};
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    ev_view view;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    view = desk_setup_audit_envelope_view(desk_setup_audit_envelope_json, 3u);
    desk_setup_audit_envelope_invoke(&view, &req);
    desk_setup_audit_envelope_check_two(test, &spec);
}

static void t_desk_setup_audit_direct_view_tail_null_refused(ctest_t *test) {
    static const desk_setup_audit_envelope_expect spec = {
        .outcome = 4u, .reason = 3u, .action = 3u, .setting = 1u};
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    ev_view view;
    req.args_bytes = 0u;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    view = desk_setup_audit_envelope_view(NULL, 0u);
    desk_setup_audit_envelope_invoke(&view, &req);
    desk_setup_audit_envelope_check_two(test, &spec);
}

static void t_desk_setup_audit_direct_unavailable_scratch_null(ctest_t *test) {
    static const desk_setup_audit_envelope_expect spec = {
        .outcome = 2u, .reason = 4u, .action = 3u, .setting = 0u};
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    ev_view view;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    desk_setup_audit_envelope_out.flags.scratch_null = true;
    view = desk_setup_audit_envelope_view(desk_setup_audit_envelope_json, 2u);
    desk_setup_audit_envelope_invoke(&view, &req);
    desk_setup_audit_envelope_check_two(test, &spec);
}

static void t_desk_setup_audit_direct_unavailable_scratch_small(ctest_t *test) {
    static const desk_setup_audit_envelope_expect spec = {
        .outcome = 2u, .reason = 4u, .action = 3u, .setting = 0u};
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    ev_view view;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    desk_setup_audit_envelope_out.flags.scratch_bytes = 1u;
    view = desk_setup_audit_envelope_view(desk_setup_audit_envelope_json, 2u);
    desk_setup_audit_envelope_invoke(&view, &req);
    desk_setup_audit_envelope_check_two(test, &spec);
}

static void t_desk_setup_audit_direct_unavailable_state_missing(ctest_t *test) {
    static const desk_setup_audit_envelope_expect spec = {
        .outcome = 2u, .reason = 4u, .action = 3u, .setting = 0u};
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    ev_view view;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    view = desk_setup_audit_envelope_view(desk_setup_audit_envelope_json, 2u);
    desk_setup_audit_envelope_reads[0].state = NULL;
    desk_setup_audit_envelope_invoke(&view, &req);
    desk_setup_audit_envelope_check_two(test, &spec);
}

static void desk_setup_audit_envelope_expect_emit_failure(ctest_t *test, uint16_t tool, const char *args) {
    call_request req = desk_setup_audit_envelope_request(tool, args);
    ev_view view;
    uint32_t length = req.args_bytes;
    CHECK(test, length <= sizeof desk_setup_audit_envelope_args);
    memcpy(desk_setup_audit_envelope_args, args, length);
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    desk_setup_audit_envelope_out.flags.allow_reserve = false;
    view = desk_setup_audit_envelope_view(desk_setup_audit_envelope_args, length);
    desk_setup_audit_envelope_invoke(&view, &req);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.reserve_calls, 1);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.event_count, 0);
    CHECK_EQ_U64(test, desk_setup_audit_total(desk_setup_bench_owners()), 0);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_direct_emit_reserve_failure_caller(ctest_t *test) {
    desk_setup_audit_envelope_expect_emit_failure(test, 4u, "{\"person\":2,\"enabled\":true}");
}

static void t_desk_setup_audit_direct_emit_reserve_failure_site(ctest_t *test) {
    desk_setup_audit_envelope_expect_emit_failure(test, 5u, "{\"channel\":1,\"site_id\":42,\"flags\":1}");
}

static void t_desk_setup_audit_direct_emit_reserve_failure_lease(ctest_t *test) {
    desk_setup_audit_envelope_expect_emit_failure(test, 6u, "{\"lease_minutes\":30}");
}

static void t_desk_setup_audit_direct_emit_reserve_failure_playbook(ctest_t *test) {
    desk_setup_audit_envelope_expect_emit_failure(test, 7u,
        "{\"channel\":2,\"name\":\"site_pb\",\"playbook_hash\":"
        "\"abababababababababababababababababababababababababababababababab\"}");
}

static void t_desk_setup_audit_direct_emit_reserve_failure_show(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    ev_view view;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    desk_setup_audit_envelope_out.flags.allow_reserve = false;
    view = desk_setup_audit_envelope_view(desk_setup_audit_envelope_json, 2u);
    desk_setup_audit_envelope_invoke(&view, &req);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.reserve_calls, 2);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.event_count, 0);
    CHECK_EQ_U64(test, desk_setup_audit_total(desk_setup_bench_owners()), 0);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_direct_null_view_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    ev_out out = {.reserve = desk_setup_audit_envelope_reserve,
                  .commit = desk_setup_audit_envelope_commit,
                  .scratch = desk_setup_audit_envelope_scratch, .host = NULL};
    ev_head head = {.kind = ASSIST_CALL_ASKED, .len = 32u, .time_us = 100};
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    desk_setup_audit_envelope_call_raw(NULL, &head, &req, &out);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.event_count, 0);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.reserve_calls, 0);
    CHECK(test, desk_setup_audit_state_same());
}

static void t_desk_setup_audit_direct_null_out_dropped(ctest_t *test) {
    call_request req = desk_setup_audit_envelope_request(3u, "{}");
    ev_head head = {.kind = ASSIST_CALL_ASKED, .len = 32u, .time_us = 100};
    ev_view view;
    CHECK(test, desk_setup_audit_open_seeded(&desk_setup_audit_envelope_bench,
                                             "owner@venue-example.test", "owner@venue-example.test"));
    desk_setup_audit_mark_state();
    desk_setup_audit_envelope_out_reset();
    view = desk_setup_audit_envelope_view(desk_setup_audit_envelope_json, 2u);
    desk_setup_audit_envelope_call_raw(&view, &head, &req, NULL);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.event_count, 0);
    CHECK_EQ_U64(test, desk_setup_audit_envelope_out.reserve_calls, 0);
    CHECK(test, desk_setup_audit_state_same());
}

CTEST_SUITE("desk_setup_audit_envelope",
            {"stored_ticket_tool_160_dropped", t_desk_setup_audit_stored_ticket_tool_160_dropped},
            {"stored_ticket_caller_0_dropped", t_desk_setup_audit_stored_ticket_caller_0_dropped},
            {"stored_ticket_caller_4_dropped", t_desk_setup_audit_stored_ticket_caller_4_dropped},
            {"stored_ticket_caller_5_dropped", t_desk_setup_audit_stored_ticket_caller_5_dropped},
            {"stored_address_system_0_dropped", t_desk_setup_audit_stored_address_system_0_dropped},
            {"stored_address_system_17_dropped", t_desk_setup_audit_stored_address_system_17_dropped},
            {"stored_address_system_1_dropped", t_desk_setup_audit_stored_address_system_1_dropped},
            {"stored_address_slot_3_dropped", t_desk_setup_audit_stored_address_slot_3_dropped},
            {"direct_ticket_reserved_dropped", t_desk_setup_audit_direct_ticket_reserved_dropped},
            {"direct_args_bytes_over_max_dropped", t_desk_setup_audit_direct_args_bytes_over_max_dropped},
            {"direct_view_tail_mismatch_refused", t_desk_setup_audit_direct_view_tail_mismatch_refused},
            {"direct_view_tail_null_refused", t_desk_setup_audit_direct_view_tail_null_refused},
            {"direct_unavailable_scratch_null", t_desk_setup_audit_direct_unavailable_scratch_null},
            {"direct_unavailable_scratch_small", t_desk_setup_audit_direct_unavailable_scratch_small},
            {"direct_unavailable_state_missing", t_desk_setup_audit_direct_unavailable_state_missing},
            {"direct_emit_reserve_failure_caller", t_desk_setup_audit_direct_emit_reserve_failure_caller},
            {"direct_emit_reserve_failure_site", t_desk_setup_audit_direct_emit_reserve_failure_site},
            {"direct_emit_reserve_failure_lease", t_desk_setup_audit_direct_emit_reserve_failure_lease},
            {"direct_emit_reserve_failure_playbook", t_desk_setup_audit_direct_emit_reserve_failure_playbook},
            {"direct_emit_reserve_failure_show", t_desk_setup_audit_direct_emit_reserve_failure_show},
            {"direct_null_view_dropped", t_desk_setup_audit_direct_null_view_dropped},
            {"direct_null_out_dropped", t_desk_setup_audit_direct_null_out_dropped})
