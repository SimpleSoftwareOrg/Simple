#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/work/club_calls/tests/club_calls_bench.h"

static const ev_entry *const club_calls_bench_foreign_entries[] = {
    &guest_console_unlocked_entry,
    &guest_monitor_up_entry,
    &guest_monitor_down_entry,
};

static const ev_catalog club_calls_bench_foreign = {
    .name = "desk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = club_calls_bench_foreign_entries,
    .entry_count = 3,
};

static const ev_bind club_calls_bench_binds[] = {
    {0, WORK_CLOCK_TICK},
    {1, WORK_CLOCK_WAKE},
    {2, WORK_OUTCALL_WANT},
    {3, WORK_OUTCALL_GO},
    {4, WORK_OUTCALL_RESULT},
    {5, WORK_OUTCALL_DONE},
    {6, WORK_OUTCALL_REQUEST_HEADERS},
    {7, WORK_OUTCALL_ANSWERED_HEADERS},
    {8, CLUB_BENCH_FOREIGN_UNLOCKED},
    {9, CLUB_BENCH_FOREIGN_MONITOR_UP},
    {10, CLUB_BENCH_FOREIGN_MONITOR_DOWN},
};

static const ev_kind_ref club_calls_bench_inputs[] = {
    {WORK_CLOCK_TICK, &clock_tick_entry},
    {WORK_CLUB_CONFIG_SET, &work_club_config_set_entry},
    {WORK_SITE_HOURS_SET, &work_site_hours_set_entry},
    {WORK_GUEST_CONSOLE_LOCKED, &work_guest_console_locked_entry},
    {CLUB_BENCH_FOREIGN_UNLOCKED, &guest_console_unlocked_entry},
    {CLUB_BENCH_FOREIGN_MONITOR_UP, &guest_monitor_up_entry},
    {CLUB_BENCH_FOREIGN_MONITOR_DOWN, &guest_monitor_down_entry},
    {WORK_OUTCALL_WANT, &outcall_want_entry},
    {WORK_OUTCALL_GO, &outcall_go_entry},
    {WORK_OUTCALL_RESULT, &outcall_result_entry},
    {WORK_OUTCALL_DONE, &outcall_done_entry},
    {WORK_OUTCALL_ANSWERED_HEADERS, &outcall_answered_headers_entry},
    {WORK_RUN_STARTED, &work_run_started_entry},
    {WORK_GATE_OPENED, &work_gate_opened_entry},
    {WORK_READBACK_STARTED, &work_readback_started_entry},
    {WORK_READBACK_ENDED, &work_readback_ended_entry},
    {WORK_GUEST_SCREEN_FRAME, &work_guest_screen_frame_entry},
    {WORK_RUN_ENDED, &work_run_ended_entry},
    {WORK_SITE_START_REFUSED, &work_site_start_refused_entry},
    {WORK_REJECTED, &work_rejected_entry},
    {WORK_RUN_STOP_WANTED, &work_run_stop_wanted_entry},
    {WORK_CLUB_JOB_CLAIMED, &work_club_job_claimed_entry},
    {WORK_CLUB_JOB_CONTENT, &work_club_job_content_entry},
    {WORK_CLUB_FAIL_DETAIL, &work_club_fail_detail_entry},
    {WORK_CONTENT_FAILED, &work_content_failed_entry},
    {WORK_CLUB_CLAIM_DONE, &work_club_claim_done_entry},
    {WORK_CLUB_REPORT_QUEUED, &work_club_report_queued_entry},
    {WORK_CLUB_REPORT_DONE, &work_club_report_done_entry},
    {WORK_RUN_WANTED, &work_run_wanted_entry},
};

static const unsigned char *club_calls_bench_get_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    club_calls_bench *bench = context;
    if (bench == NULL || bench->blob.present == 0u || hash == NULL || bytes == NULL) return NULL;
    if (memcmp(bench->blob.hash, hash, 32u) != 0) return NULL;
    *bytes = bench->blob.bytes;
    return bench->blob.data;
}

static bool club_calls_bench_bytes_contain(const unsigned char *hay, uint32_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    if (hay == NULL || nlen == 0u || hay_len < nlen) return false;
    for (uint32_t pos = 0u; pos + nlen <= hay_len; pos++) {
        if (memcmp(hay + pos, needle, nlen) == 0) return true;
    }
    return false;
}

static evtest_rc club_calls_bench_wire(club_calls_bench *bench, evwire_report *report) {
    evtest_config cfg;
    evtest_kit_config extra;
    bench->initial.console_locked = 1u;
    bench->outcall_initial.blobs.system = 8u;
    bench->instances[0] = (ev_instance){
        .module = &club_calls_module, .state = &bench->state, .initial = &bench->initial,
        .state_bytes = sizeof bench->state, .binds = club_calls_bench_binds,
        .bind_count = sizeof club_calls_bench_binds / sizeof club_calls_bench_binds[0]};
    bench->sub = (ev_subsystem){.name = "work", .catalog = &work_catalog, .instances = bench->instances, .instance_count = 1};
    cfg = (evtest_config){
        .system_name = "desk", .subsystem = &bench->sub, .foreign = &club_calls_bench_foreign,
        .module = "work.club_calls", .area = bench->area, .area_bytes = sizeof bench->area,
        .scratch = bench->scratch, .scratch_bytes = sizeof bench->scratch, .system_number = 8u};
    extra = (evtest_kit_config){
        .journal = bench->journal, .journal_bytes = sizeof bench->journal, .step_bytes = CLUB_BENCH_AREA_BYTES,
        .inputs = club_calls_bench_inputs, .input_count = sizeof club_calls_bench_inputs / sizeof club_calls_bench_inputs[0],
        .blobs = club_calls_bench_get_blob, .blob_context = bench};
    return evtest_kit_open(&bench->kit, &cfg, &extra, report);
}

bool club_calls_bench_open(club_calls_bench *bench) {
    evwire_report report;
    memset(bench, 0, sizeof *bench);
    bench->time_us = INT64_C(1700000000000000);
    return club_calls_bench_wire(bench, &report) == EVTEST_OK;
}

bool club_calls_bench_step(club_calls_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench->time_us};
    return evtest_kit_step(&bench->kit, &event) == EVTEST_OK;
}

bool club_calls_bench_config(club_calls_bench *bench, uint32_t renew_s, uint32_t base_s, uint32_t max_s) {
    club_calls_config_text parts = {
        .host = core_str_from_cstr("club.test.example"),
        .path = core_str_from_cstr("/mcp"),
        .secret_name = core_str_from_cstr("DESK_CLUB_TOKEN"),
    };
    work_club_config_set header = {
        .lease_renew_s = renew_s, .report_backoff_base_s = base_s, .report_backoff_max_s = max_s,
        .host_bytes = 17u, .path_bytes = 4u, .secret_name_bytes = 15u, .budget_ms = 5000u,
    };
    uint32_t len = club_calls_pack_config(&header, &parts, bench->work_buf, 512u);
    return len > 0u && club_calls_bench_step(bench, WORK_CLUB_CONFIG_SET, bench->work_buf, len);
}

bool club_calls_bench_unlock(club_calls_bench *bench) {
    guest_console_unlocked event = {0};
    return club_calls_bench_step(bench, CLUB_BENCH_FOREIGN_UNLOCKED, &event, sizeof event);
}

bool club_calls_bench_monitor_up(club_calls_bench *bench) {
    guest_monitor_up event = {.session_num = 1u};
    return club_calls_bench_step(bench, CLUB_BENCH_FOREIGN_MONITOR_UP, &event, sizeof event);
}

bool club_calls_bench_monitor_down(club_calls_bench *bench) {
    guest_monitor_down event = {.session_num = 1u, .reason = 1u};
    return club_calls_bench_step(bench, CLUB_BENCH_FOREIGN_MONITOR_DOWN, &event, sizeof event);
}

bool club_calls_bench_tick(club_calls_bench *bench, uint32_t missed) {
    clock_tick event = {.missed = missed};
    bench->time_us += (int64_t)(1u + missed) * INT64_C(1000000);
    return club_calls_bench_step(bench, WORK_CLOCK_TICK, &event, sizeof event);
}

bool club_calls_bench_restart(club_calls_bench *bench, uint64_t starts) {
    if (evtest_kit_refold(&bench->kit) != EVTEST_OK) return false;
    return evtest_kit_start(&bench->kit, starts, bench->time_us) == EVTEST_OK;
}

bool club_calls_bench_answer(club_calls_bench *bench, uint64_t go_seq, uint16_t status, const char *body) {
    size_t raw_len = strlen(body);
    uint32_t body_len = 0u;
    outcall_answered_headers event = {.go_seq = go_seq, .status = status, .outcome = OUTCALL_OUTCOME_OK, .exchanged = 1u};
    if (raw_len > CLUB_BENCH_BLOB_MAX) return false;
    memcpy(&body_len, &raw_len, sizeof body_len);
    event.body_bytes = body_len;
    memcpy(bench->work_buf, &event, sizeof event);
    if (body_len > 0u) memcpy(bench->work_buf + sizeof event, body, body_len);
    return club_calls_bench_step(bench, WORK_OUTCALL_ANSWERED_HEADERS, bench->work_buf, OUTCALL_ANSWERED_HEADERS_BYTES + body_len);
}

bool club_calls_bench_answer_blob(club_calls_bench *bench, uint64_t go_seq, uint16_t status, const char *body) {
    size_t raw_len = strlen(body);
    uint32_t body_len = 0u;
    outcall_answered_headers event = {.go_seq = go_seq, .status = status, .outcome = OUTCALL_OUTCOME_OK,
                              .in_blob = 1u, .exchanged = 1u};
    if (raw_len > CLUB_BENCH_BLOB_MAX || !sha256_of(body, raw_len, event.blob_hash)) return false;
    memcpy(&body_len, &raw_len, sizeof body_len);
    memcpy(bench->blob.hash, event.blob_hash, 32u);
    memcpy(bench->blob.data, body, body_len);
    bench->blob.bytes = body_len;
    bench->blob.present = 1u;
    return club_calls_bench_step(bench, WORK_OUTCALL_ANSWERED_HEADERS, &event, sizeof event);
}

bool club_calls_bench_answer_outcome(club_calls_bench *bench, uint64_t go_seq, uint8_t outcome, uint16_t status) {
    outcall_answered_headers event = {.go_seq = go_seq, .status = status, .outcome = outcome, .exchanged = 0u};
    return club_calls_bench_step(bench, WORK_OUTCALL_ANSWERED_HEADERS, &event, sizeof event);
}

const club_calls_state *club_calls_bench_state(const club_calls_bench *bench) {
    uint32_t bytes = 0u;
    const club_calls_state *ptr = evtest_state(&bench->kit.bench, "work.club_calls", &bytes);
    if (ptr == NULL || bytes != sizeof *ptr) return NULL;
    return ptr;
}

bool club_calls_bench_find_out(const club_calls_bench *bench, uint16_t kind, ev_head *head,
                               const unsigned char **payload) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t index = 0u; index < count; index++) {
        ev_head item;
        const unsigned char *ptr = NULL;
        if (!evtest_output(&bench->kit.bench, index, &item, &ptr)) return false;
        if (item.kind == kind) {
            if (head != NULL) *head = item;
            if (payload != NULL) *payload = ptr;
            return true;
        }
    }
    return false;
}

uint32_t club_calls_bench_count_out(const club_calls_bench *bench, uint16_t kind) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    uint32_t matches = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        ev_head item;
        const unsigned char *ptr = NULL;
        if (!evtest_output(&bench->kit.bench, index, &item, &ptr)) break;
        if (item.kind == kind) matches += 1u;
    }
    return matches;
}

bool club_calls_bench_journal_has(const club_calls_bench *bench, const char *needle) {
    return club_calls_bench_bytes_contain(bench->journal, bench->kit.journal_used, needle);
}

bool club_calls_bench_outputs_have(const club_calls_bench *bench, const char *needle) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t index = 0u; index < count; index++) {
        ev_head item;
        const unsigned char *ptr = NULL;
        if (!evtest_output(&bench->kit.bench, index, &item, &ptr)) return true;
        if (club_calls_bench_bytes_contain(ptr, item.len, needle)) return true;
    }
    return false;
}

void club_calls_bench_fill(uint8_t *dst, uint32_t len, uint8_t seed) {
    for (uint32_t index = 0u; index < len; index++) {
        uint32_t value = ((uint32_t)seed + index) & 0xFFu;
        memcpy(&dst[index], &value, 1u);
    }
}
