#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/content_bind/content_bind.h"

enum {
    CBH_FOREIGN_UNLOCKED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    CBH_FOREIGN_MONITOR_UP = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    CBH_FOREIGN_MONITOR_DOWN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2
};

typedef struct cbh_bench {
    evtest_kit kit;
    ev_instance inst;
    ev_subsystem subsys;
    content_bind_state state;
    uint8_t blob_hash[32];
    const unsigned char *blob_bytes;
    uint32_t blob_len;
    uint8_t blob_used;
    _Alignas(8) unsigned char area[131072];
    _Alignas(8) unsigned char scratch[CBIND_SCRATCH_BYTES];
    _Alignas(8) unsigned char journal[131072];
} cbh_bench;

static const ev_entry *const cbh_foreign_entries[] = {
    &guest_console_unlocked_entry,
    &guest_monitor_up_entry,
    &guest_monitor_down_entry,
};

static const ev_catalog cbh_foreign = {
    .name = "desk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = cbh_foreign_entries,
    .entry_count = 3,
};

static const ev_kind_ref cbh_inputs[] = {
    {.kind = WORK_CLUB_CONFIG_SET, .entry = &work_club_config_set_entry},
    {.kind = WORK_GUEST_CONSOLE_LOCKED, .entry = &work_guest_console_locked_entry},
    {.kind = CBH_FOREIGN_UNLOCKED, .entry = &guest_console_unlocked_entry},
    {.kind = CBH_FOREIGN_MONITOR_UP, .entry = &guest_monitor_up_entry},
    {.kind = CBH_FOREIGN_MONITOR_DOWN, .entry = &guest_monitor_down_entry},
    {.kind = WORK_CLUB_JOB_CONTENT, .entry = &work_club_job_content_entry},
    {.kind = WORK_OUTCALL_GO, .entry = &outcall_go_entry},
    {.kind = WORK_OUTCALL_ANSWERED_HEADERS, .entry = &outcall_answered_headers_entry},
    {.kind = WORK_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
    {.kind = WORK_CLOCK_TICK, .entry = &clock_tick_entry},
};

static const ev_bind cbh_binds[] = {
    {0, WORK_CLOCK_TICK}, {1, WORK_CLOCK_WAKE}, {2, WORK_OUTCALL_WANT}, {3, WORK_OUTCALL_GO},
    {4, WORK_OUTCALL_RESULT}, {5, WORK_OUTCALL_DONE}, {6, WORK_OUTCALL_REQUEST_HEADERS},
    {7, WORK_OUTCALL_ANSWERED_HEADERS}, {8, CBH_FOREIGN_UNLOCKED},
    {9, CBH_FOREIGN_MONITOR_UP}, {10, CBH_FOREIGN_MONITOR_DOWN},
};

static const unsigned char *cbh_blob_fn(void *context, const unsigned char *hash, uint32_t *bytes) {
    cbh_bench *bench = context;
    if (bench->blob_used == 0u || memcmp(bench->blob_hash, hash, 32u) != 0) return NULL;
    *bytes = bench->blob_len;
    return bench->blob_bytes;
}

static bool cbh_open(ctest_t *test, cbh_bench *bench) {
    evtest_config cfg;
    evtest_kit_config extra;
    evwire_report report;
    memset(bench, 0, sizeof *bench);
    bench->inst = (ev_instance){.module = &content_bind_module, .state = &bench->state,
                                .state_bytes = sizeof bench->state, .binds = cbh_binds, .bind_count = 11};
    bench->subsys = (ev_subsystem){.name = "work", .catalog = &work_catalog,
                                   .instances = &bench->inst, .instance_count = 1};
    cfg = (evtest_config){.system_name = "desk", .subsystem = &bench->subsys, .foreign = &cbh_foreign,
                          .module = "work.content_bind", .system_number = 8u,
                          .area = bench->area, .area_bytes = sizeof bench->area,
                          .scratch = bench->scratch, .scratch_bytes = sizeof bench->scratch};
    extra = (evtest_kit_config){.journal = bench->journal, .journal_bytes = sizeof bench->journal,
                                .step_bytes = 65536u, .inputs = cbh_inputs,
                                .input_count = sizeof cbh_inputs / sizeof cbh_inputs[0],
                                .blobs = cbh_blob_fn, .blob_context = bench};
    CHECK_EQ_I64(test, evtest_kit_open(&bench->kit, &cfg, &extra, &report), EVTEST_OK);
    return report.finding == 0u;
}

static void cbh_prime(ctest_t *test, cbh_bench *bench) {
    static unsigned char cfg_buf[128];
    const char host[] = "club.example";
    const char path[] = "/mcp";
    const char secret[] = "DESK_CLUB_TOKEN";
    work_club_config_set cfg = {.host_bytes = 12u, .path_bytes = 4u, .secret_name_bytes = 15u, .budget_ms = 5000u};
    guest_console_unlocked unl = {0};
    guest_monitor_up mon = {0};
    memcpy(cfg_buf, &cfg, sizeof cfg);
    memcpy(cfg_buf + sizeof cfg, host, 12u);
    memcpy(cfg_buf + sizeof cfg + 12u, path, 4u);
    memcpy(cfg_buf + sizeof cfg + 16u, secret, 15u);
    CHECK_EQ_I64(test, evtest_kit_start(&bench->kit, 1u, 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold(&bench->kit, &(evtest_event){WORK_CLUB_CONFIG_SET, sizeof cfg + 31u, cfg_buf, 1000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold(&bench->kit, &(evtest_event){CBH_FOREIGN_UNLOCKED, sizeof unl, &unl, 1000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold(&bench->kit, &(evtest_event){CBH_FOREIGN_MONITOR_UP, sizeof mon, &mon, 1000000, true}), EVTEST_OK);
}

static bool cbh_find_kind(const evtest *bench, uint16_t kind, ev_head *head, const unsigned char **payload) {
    uint32_t count = evtest_output_count(bench);
    for (uint32_t index = count; index > 0u; index--) {
        ev_head item;
        const unsigned char *ptr = NULL;
        if (evtest_output(bench, index - 1u, &item, &ptr) && item.kind == kind) {
            if (head != NULL) *head = item;
            if (payload != NULL) *payload = ptr;
            return true;
        }
    }
    return false;
}

static bool cbh_seg(const unsigned char *payload, uint32_t len, uint32_t *offset, const char *lit) {
    size_t lit_len = strlen(lit);
    if (*offset > len || lit_len > len - *offset || memcmp(payload + *offset, lit, lit_len) != 0) return false;
    *offset += (uint32_t)lit_len;
    return true;
}

static bool cbh_contains(const unsigned char *body, uint32_t len, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0u || len < nlen) return false;
    for (uint32_t pos = 0u; pos + nlen <= len; pos++) {
        if (memcmp(body + pos, needle, nlen) == 0) return true;
    }
    return false;
}

static bool cbh_hdr_lens_ok(const outcall_request_headers *req) {
    uint8_t name_lens[4] = {req->header_name_bytes_1, req->header_name_bytes_2,
                            req->header_name_bytes_3, req->header_name_bytes_4};
    uint16_t value_lens[4] = {req->header_value_bytes_1, req->header_value_bytes_2,
                              req->header_value_bytes_3, req->header_value_bytes_4};
    static const uint8_t name_want[4] = {20u, 10u, 8u, 0u};
    static const uint16_t value_want[4] = {10u, 10u, 7u, 0u};
    for (size_t index = 0u; index < 4u; index++) {
        if (name_lens[index] != name_want[index]) return false;
        if (value_lens[index] != value_want[index]) return false;
        if (req->header_secret[index] != 0u) return false;
    }
    return req->header_count == 3u;
}

static bool cbh_hdr_segs_ok(const unsigned char *payload, uint32_t len, uint32_t offset) {
    static const char *const texts[6] = {"MCP-Protocol-Version", "Mcp-Method", "Mcp-Name",
                                         "2026-07-28", "tools/call", "posting"};
    for (size_t index = 0u; index < 6u; index++) {
        if (!cbh_seg(payload, len, &offset, texts[index])) return false;
    }
    return offset == len;
}

static bool cbh_headers_ok(const unsigned char *payload, uint32_t len, const outcall_request_headers *req) {
    uint32_t offset = (uint32_t)sizeof *req + req->method_bytes + req->host_bytes + req->path_bytes +
                      req->type_bytes + req->auth_bytes + req->capture_bytes + req->body_bytes;
    if (!cbh_hdr_lens_ok(req)) return false;
    return cbh_hdr_segs_ok(payload, len, offset);
}

static bool cbh_step_to_request(ctest_t *test, cbh_bench *bench, ev_head *req_head, const unsigned char **req_ptr) {
    static const char json[] = "{\"title\":\"Ok\"}";
    work_club_job_content job = {.lease_seq = 5u, .site_id = 1u, .text_bytes = sizeof json - 1u,
                                 .flags = 0u, .has_text_blob = 1u, .image_count = 0u, .committed = 1u};
    clock_tick tick = {0};
    outcall_go go_event = {.starts = 1u, .call = 1u, .service = 2u, .operation = 1u, .budget_ms = 5000u};
    job.job_id[0] = 1u;
    job.pub_id[0] = 2u;
    CHECK(test, sha256_of(json, sizeof json - 1u, job.text_blob_hash));
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_CLUB_JOB_CONTENT, sizeof job, &job, 2000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_CLOCK_TICK, sizeof tick, &tick, 3000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_OUTCALL_GO, sizeof go_event, &go_event, 3000000, true}), EVTEST_OK);
    return cbh_find_kind(&bench->kit.bench, WORK_OUTCALL_REQUEST_HEADERS, req_head, req_ptr);
}

static void cbh_check_bytes(ctest_t *test, const unsigned char *request, uint32_t len) {
    static const uint8_t kept[SHA256_BYTES] = {
        0x40u, 0x76u, 0x7fu, 0x26u, 0x47u, 0xc4u, 0xccu, 0x08u, 0xafu, 0xd4u, 0x17u, 0xb2u, 0x56u, 0x64u, 0xa6u, 0x57u,
        0x25u, 0x38u, 0x88u, 0xa8u, 0xa4u, 0x46u, 0x14u, 0x34u, 0xa8u, 0x30u, 0x6cu, 0x44u, 0x95u, 0x90u, 0x6au, 0xdeu};
    uint8_t digest[SHA256_BYTES];
    CHECK(test, sha256_of(request, len, digest));
    CHECK_EQ_MEM(test, digest, sizeof digest, kept, sizeof kept);
}

static void cbh_check_blob_request(ctest_t *test, const unsigned char *request_ptr, const ev_head *req_head) {
    outcall_request_headers req;
    const unsigned char *body;
    CHECK(test, request_ptr != NULL && req_head->len >= sizeof req);
    if (request_ptr == NULL) return;
    memcpy(&req, request_ptr, sizeof req);
    CHECK(test, cbh_headers_ok(request_ptr, req_head->len, &req));
    body = request_ptr + sizeof req + req.method_bytes + req.host_bytes + req.path_bytes +
           req.type_bytes + req.auth_bytes + req.capture_bytes;
    CHECK(test, req.body_bytes > 0u && req.body_bytes < 512u && req.auth_bytes > 0u);
    CHECK(test, cbh_contains(body, req.body_bytes, "\"action\":\"desk_blob\""));
    CHECK(test, cbh_contains(body, req.body_bytes, "\"name\":\"posting\""));
    cbh_check_bytes(test, request_ptr, req_head->len);
}

static void t_cbh_blob_request_carries_literal_mcp_headers(ctest_t *test) {
    static cbh_bench bench;
    const unsigned char *request_ptr = NULL;
    ev_head req_head;
    CHECK(test, cbh_open(test, &bench));
    cbh_prime(test, &bench);
    CHECK(test, cbh_step_to_request(test, &bench, &req_head, &request_ptr));
    cbh_check_blob_request(test, request_ptr, &req_head);
}

static const char cbh_envelope[] =
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\","
    "\"text\":\"{\\\"title\\\":\\\"Ok\\\"}\"}],\"isError\":false}}";

static void cbh_answer_new(ctest_t *test, cbh_bench *bench, ev_head *req_head) {
    outcall_answered_headers ans = {.go_seq = req_head->cause, .status = 200u, .outcome = OUTCALL_OUTCOME_OK,
                                    .in_blob = 1u, .exchanged = 1u};
    memcpy(ans.blob_hash, bench->blob_hash, 32u);
    CHECK_EQ_I64(test, evtest_kit_step(&bench->kit, &(evtest_event){WORK_OUTCALL_ANSWERED_HEADERS, sizeof ans, &ans, 3000000, true}), EVTEST_OK);
}

static void cbh_answer_old(ctest_t *test, cbh_bench *bench, ev_head *req_head) {
    outcall_answered legacy = {.go_seq = req_head->cause, .status = 200u, .outcome = OUTCALL_OUTCOME_OK,
                               .in_blob = 1u, .exchanged = 1u};
    outcall_result result = {.go_seq = req_head->cause, .outcome = OUTCALL_OUTCOME_OK, .exchanged = 1u};
    memcpy(legacy.blob_hash, bench->blob_hash, 32u);
    CHECK_EQ_I64(test, evtest_kit_fold(&bench->kit, &(evtest_event){WORK_OUTCALL_ANSWERED, sizeof legacy, &legacy, 3000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold(&bench->kit, &(evtest_event){WORK_OUTCALL_RESULT, sizeof result, &result, 3000000, true}), EVTEST_OK);
}

static void t_cbh_old_answered_kind_folds_same_state(ctest_t *test) {
    static cbh_bench new_bench;
    static cbh_bench old_bench;
    static content_bind_state new_state;
    const unsigned char *request_ptr = NULL;
    ev_head req_head;
    CHECK(test, cbh_open(test, &new_bench));
    cbh_prime(test, &new_bench);
    CHECK(test, cbh_step_to_request(test, &new_bench, &req_head, &request_ptr));
    CHECK(test, sha256_of(cbh_envelope, sizeof cbh_envelope - 1u, new_bench.blob_hash));
    new_bench.blob_bytes = (const unsigned char *)cbh_envelope;
    new_bench.blob_len = sizeof cbh_envelope - 1u;
    new_bench.blob_used = 1u;
    cbh_answer_new(test, &new_bench, &req_head);
    memcpy(&new_state, &new_bench.state, sizeof new_state);
    CHECK(test, cbh_open(test, &old_bench));
    cbh_prime(test, &old_bench);
    CHECK(test, cbh_step_to_request(test, &old_bench, &req_head, &request_ptr));
    memcpy(old_bench.blob_hash, new_bench.blob_hash, 32u);
    old_bench.blob_bytes = (const unsigned char *)cbh_envelope;
    old_bench.blob_len = sizeof cbh_envelope - 1u;
    old_bench.blob_used = 1u;
    cbh_answer_old(test, &old_bench, &req_head);
    CHECK_EQ_MEM(test, &new_state, sizeof new_state, &old_bench.state, sizeof old_bench.state);
}

CTEST_SUITE("content_bind_headers",
            {"cbind_blob_request_carries_literal_mcp_headers",
             t_cbh_blob_request_carries_literal_mcp_headers},
            {"cbind_old_answered_kind_folds_same_state", t_cbh_old_answered_kind_folds_same_state})
