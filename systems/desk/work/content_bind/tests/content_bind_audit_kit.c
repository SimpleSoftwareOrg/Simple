#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/content_bind/content_bind.h"

enum {
    CONTENT_BIND_AUDIT_FOREIGN_UNLOCKED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    CONTENT_BIND_AUDIT_FOREIGN_MONITOR_UP = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    CONTENT_BIND_AUDIT_FOREIGN_MONITOR_DOWN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2
};

typedef struct content_bind_audit_blob {
    uint8_t hash[32];
    const void *bytes;
    uint32_t len;
    uint8_t used;
} content_bind_audit_blob;

typedef struct content_bind_audit_bench {
    evtest_kit kit;
    content_bind_state state;
    content_bind_state saved;
    ev_instance inst;
    ev_subsystem subsys;
    content_bind_audit_blob blobs[8];
    outcall_answered_headers reply;
    outcall_result result;
    cbind_done_arg done_arg;
    const void *inline_bytes;
    uint32_t inline_len;
    uint64_t go_seq;
    _Alignas(8) unsigned char area[131072];
    _Alignas(8) unsigned char scratch[CBIND_SCRATCH_BYTES];
    _Alignas(8) unsigned char journal[131072];
} content_bind_audit_bench;

static content_bind_audit_bench content_bind_audit_fixture;

static const ev_entry *const content_bind_audit_foreign_entries[] = {
    &guest_console_unlocked_entry,
    &guest_monitor_up_entry,
    &guest_monitor_down_entry
};

static const ev_catalog content_bind_audit_foreign = {
    .name = "desk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = content_bind_audit_foreign_entries,
    .entry_count = 3
};

static const ev_kind_ref content_bind_audit_inputs[] = {
    {.kind = WORK_CLUB_CONFIG_SET, .entry = &work_club_config_set_entry},
    {.kind = WORK_GUEST_CONSOLE_LOCKED, .entry = &work_guest_console_locked_entry},
    {.kind = CONTENT_BIND_AUDIT_FOREIGN_UNLOCKED, .entry = &guest_console_unlocked_entry},
    {.kind = CONTENT_BIND_AUDIT_FOREIGN_MONITOR_UP, .entry = &guest_monitor_up_entry},
    {.kind = CONTENT_BIND_AUDIT_FOREIGN_MONITOR_DOWN, .entry = &guest_monitor_down_entry},
    {.kind = WORK_CLUB_JOB_CONTENT, .entry = &work_club_job_content_entry},
    {.kind = WORK_OUTCALL_GO, .entry = &outcall_go_entry},
    {.kind = WORK_OUTCALL_ANSWERED_HEADERS, .entry = &outcall_answered_headers_entry},
    {.kind = WORK_OUTCALL_DONE, .entry = &outcall_done_entry},
    {.kind = WORK_MEDIA_STAGED, .entry = &work_media_staged_entry},
    {.kind = WORK_CLOCK_TICK, .entry = &clock_tick_entry}
};

static const ev_bind content_bind_audit_binds[] = {
    {0, WORK_CLOCK_TICK}, {1, WORK_CLOCK_WAKE}, {2, WORK_OUTCALL_WANT}, {3, WORK_OUTCALL_GO},
    {4, WORK_OUTCALL_RESULT}, {5, WORK_OUTCALL_DONE}, {6, WORK_OUTCALL_REQUEST_HEADERS},
    {7, WORK_OUTCALL_ANSWERED_HEADERS}, {8, CONTENT_BIND_AUDIT_FOREIGN_UNLOCKED},
    {9, CONTENT_BIND_AUDIT_FOREIGN_MONITOR_UP}, {10, CONTENT_BIND_AUDIT_FOREIGN_MONITOR_DOWN}
};

static const unsigned char *content_bind_audit_blob_fn(void *context, const unsigned char *hash, uint32_t *bytes) {
    content_bind_audit_bench *bench = context;
    for (uint32_t slot = 0u; slot < 8u; slot++) {
        if (bench->blobs[slot].used != 0u && memcmp(bench->blobs[slot].hash, hash, 32u) == 0) {
            *bytes = bench->blobs[slot].len;
            return bench->blobs[slot].bytes;
        }
    }
    *bytes = 0u;
    return NULL;
}

static void content_bind_audit_prepare_instances(void) {
    memset(&content_bind_audit_fixture, 0, sizeof content_bind_audit_fixture);
    content_bind_audit_fixture.inst = (ev_instance){
        .module = &content_bind_module,
        .state = &content_bind_audit_fixture.state,
        .state_bytes = sizeof content_bind_audit_fixture.state,
        .binds = content_bind_audit_binds,
        .bind_count = 11
    };
    content_bind_audit_fixture.subsys = (ev_subsystem){
        .name = "work",
        .catalog = &work_catalog,
        .instances = &content_bind_audit_fixture.inst,
        .instance_count = 1
    };
}

void content_bind_audit_open(ctest_t *test) {
    evwire_report report;
    evtest_config config;
    evtest_kit_config extra;
    content_bind_audit_prepare_instances();
    config = (evtest_config){
        .system_name = "desk",
        .subsystem = &content_bind_audit_fixture.subsys,
        .foreign = &content_bind_audit_foreign,
        .module = "work.content_bind",
        .system_number = 8u,
        .area = content_bind_audit_fixture.area,
        .area_bytes = sizeof content_bind_audit_fixture.area,
        .scratch = content_bind_audit_fixture.scratch,
        .scratch_bytes = sizeof content_bind_audit_fixture.scratch
    };
    extra = (evtest_kit_config){
        .journal = content_bind_audit_fixture.journal,
        .journal_bytes = sizeof content_bind_audit_fixture.journal,
        .step_bytes = 65536u,
        .inputs = content_bind_audit_inputs,
        .input_count = sizeof content_bind_audit_inputs / sizeof content_bind_audit_inputs[0],
        .blobs = content_bind_audit_blob_fn,
        .blob_context = &content_bind_audit_fixture
    };
    CHECK_EQ_I64(test, evtest_kit_open(&content_bind_audit_fixture.kit, &config, &extra, &report), EVTEST_OK);
    CHECK_EQ_U64(test, report.bytes, 0u);
}

void content_bind_audit_prime(ctest_t *test) {
    static unsigned char cfg_buf[128];
    const char host[] = "club.example";
    const char path[] = "/mcp";
    const char secret[] = "DESK_CLUB_TOKEN";
    work_club_config_set cfg = {.host_bytes = 12u, .path_bytes = 4u, .secret_name_bytes = 15u, .budget_ms = 5000u};
    guest_console_unlocked unlocked = {0};
    guest_monitor_up monitor = {0};
    memcpy(cfg_buf, &cfg, sizeof cfg);
    memcpy(cfg_buf + sizeof cfg, host, 12u);
    memcpy(cfg_buf + sizeof cfg + 12u, path, 4u);
    memcpy(cfg_buf + sizeof cfg + 16u, secret, 15u);
    CHECK_EQ_I64(test, evtest_kit_start(&content_bind_audit_fixture.kit, 1u, 1000000), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold(&content_bind_audit_fixture.kit,
        &(evtest_event){WORK_CLUB_CONFIG_SET, sizeof cfg + 31u, cfg_buf, 1000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold(&content_bind_audit_fixture.kit,
        &(evtest_event){CONTENT_BIND_AUDIT_FOREIGN_UNLOCKED, sizeof unlocked, &unlocked, 1000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_fold(&content_bind_audit_fixture.kit,
        &(evtest_event){CONTENT_BIND_AUDIT_FOREIGN_MONITOR_UP, sizeof monitor, &monitor, 1000000, true}), EVTEST_OK);
}

void content_bind_audit_start(ctest_t *test) {
    content_bind_audit_open(test);
    CHECK_EQ_I64(test, evtest_kit_start(&content_bind_audit_fixture.kit, 1u, 1000000), EVTEST_OK);
}

void content_bind_audit_put_blob(uint32_t slot, const void *bytes, size_t bytes_len) {
    uint8_t digest[32];
    uint32_t stored = 0u;
    if (slot >= 8u || bytes_len > UINT32_MAX || !sha256_of(bytes, bytes_len, digest)) return;
    stored = (uint32_t)bytes_len;
    content_bind_audit_fixture.blobs[slot] = (content_bind_audit_blob){
        .bytes = bytes, .len = stored, .used = 1u};
    memcpy(content_bind_audit_fixture.blobs[slot].hash, digest, 32u);
}

uint8_t *content_bind_audit_blob_hash(uint32_t slot) {
    if (slot >= 8u) return NULL;
    return content_bind_audit_fixture.blobs[slot].hash;
}

const content_bind_state *content_bind_audit_state(void) {
    return &content_bind_audit_fixture.state;
}

evtest_kit *content_bind_audit_kit(void) {
    return &content_bind_audit_fixture.kit;
}

outcall_answered_headers *content_bind_audit_reply(void) {
    return &content_bind_audit_fixture.reply;
}

const outcall_result *content_bind_audit_result(void) {
    return &content_bind_audit_fixture.result;
}

const cbind_done_arg *content_bind_audit_done_arg(void) {
    return &content_bind_audit_fixture.done_arg;
}

void content_bind_audit_snapshot(void) {
    memcpy(&content_bind_audit_fixture.saved, &content_bind_audit_fixture.state,
           sizeof content_bind_audit_fixture.saved);
}

void content_bind_audit_state_same(ctest_t *test) {
    CHECK_EQ_MEM(test, &content_bind_audit_fixture.saved, sizeof content_bind_audit_fixture.saved,
                 &content_bind_audit_fixture.state, sizeof content_bind_audit_fixture.state);
}

bool content_bind_audit_find_kind(uint16_t kind, ev_head *out_head, const unsigned char **out_payload) {
    const evtest *bench = &content_bind_audit_fixture.kit.bench;
    uint32_t count = evtest_output_count(bench);
    for (uint32_t index = count; index > 0u; index--) {
        ev_head head;
        const unsigned char *ptr = NULL;
        if (evtest_output(bench, index - 1u, &head, &ptr) && head.kind == kind) {
            if (out_head != NULL) *out_head = head;
            if (out_payload != NULL) *out_payload = ptr;
            return true;
        }
    }
    return false;
}

uint32_t content_bind_audit_count_kind(uint16_t kind) {
    const evtest *bench = &content_bind_audit_fixture.kit.bench;
    uint32_t count = 0u;
    uint32_t total = evtest_output_count(bench);
    for (uint32_t index = 0u; index < total; index++) {
        ev_head head;
        if (evtest_output(bench, index, &head, NULL) && head.kind == kind) count += 1u;
    }
    return count;
}

void content_bind_audit_expect_count(ctest_t *test, uint16_t kind, uint64_t expected) {
    CHECK_EQ_U64(test, content_bind_audit_count_kind(kind), expected);
}

void content_bind_audit_seed_job(work_club_job_content *job, uint32_t text_len) {
    memset(job, 0, sizeof *job);
    job->lease_seq = 9u;
    job->site_id = 3u;
    job->text_bytes = text_len;
    job->has_text_blob = 1u;
    job->committed = 1u;
    job->job_id[0] = 3u;
    job->pub_id[0] = 4u;
}

evtest_rc content_bind_audit_try_job(const work_club_job_content *job, const work_club_image_ref *image) {
    static unsigned char buffer[sizeof(work_club_job_content) + WORK_CONTENT_IMAGES_MAX * WORK_CLUB_IMAGE_REF_BYTES];
    uint32_t tail_bytes = (uint32_t)job->image_count * WORK_CLUB_IMAGE_REF_BYTES;
    memcpy(buffer, job, sizeof *job);
    if (tail_bytes > 0u) memcpy(buffer + sizeof *job, image, tail_bytes);
    return evtest_kit_step(&content_bind_audit_fixture.kit,
        &(evtest_event){WORK_CLUB_JOB_CONTENT, sizeof *job + tail_bytes, buffer, 2000000, true});
}

void content_bind_audit_step_job(ctest_t *test, const work_club_job_content *job, const work_club_image_ref *image) {
    CHECK_EQ_I64(test, content_bind_audit_try_job(job, image), EVTEST_OK);
}

void content_bind_audit_step_go(ctest_t *test, uint16_t service, uint16_t operation, uint32_t call) {
    outcall_go go_event = {.starts = 1u, .call = call, .service = service, .operation = operation, .budget_ms = 5000u};
    CHECK_EQ_I64(test, evtest_kit_step(&content_bind_audit_fixture.kit,
        &(evtest_event){WORK_OUTCALL_GO, sizeof go_event, &go_event, 3000000, true}), EVTEST_OK);
}

void content_bind_audit_wait(ctest_t *test) {
    clock_tick tick = {0};
    outcall_go go_event = {.starts = 1u, .call = 1u, .service = 2u, .operation = 1u, .budget_ms = 5000u};
    ev_head request_head = {0};
    CHECK_EQ_I64(test, evtest_kit_step(&content_bind_audit_fixture.kit,
        &(evtest_event){WORK_CLOCK_TICK, sizeof tick, &tick, 3000000, true}), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_step(&content_bind_audit_fixture.kit,
        &(evtest_event){WORK_OUTCALL_GO, sizeof go_event, &go_event, 3000000, true}), EVTEST_OK);
    CHECK(test, content_bind_audit_find_kind(WORK_OUTCALL_REQUEST_HEADERS, &request_head, NULL));
    content_bind_audit_fixture.go_seq = request_head.cause;
}

void content_bind_audit_open_text(ctest_t *test, const char *job_text, uint32_t job_len) {
    work_club_job_content job;
    content_bind_audit_seed_job(&job, job_len);
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    CHECK(test, sha256_of(job_text, job_len, job.text_blob_hash));
    content_bind_audit_step_job(test, &job, NULL);
    content_bind_audit_wait(test);
}

void content_bind_audit_default_reply(void) {
    content_bind_audit_fixture.reply = (outcall_answered_headers){
        .go_seq = content_bind_audit_fixture.go_seq,
        .status = 200u,
        .outcome = OUTCALL_OUTCOME_OK,
        .in_blob = 1u,
        .exchanged = 1u
    };
    content_bind_audit_fixture.inline_bytes = NULL;
    content_bind_audit_fixture.inline_len = 0u;
}

void content_bind_audit_reply_envelope(const void *envelope, size_t envelope_len) {
    content_bind_audit_default_reply();
    content_bind_audit_put_blob(0u, envelope, envelope_len);
    memcpy(content_bind_audit_fixture.reply.blob_hash, content_bind_audit_fixture.blobs[0].hash, 32u);
}

void content_bind_audit_step_reply(ctest_t *test) {
    static unsigned char buffer[sizeof(outcall_answered_headers) + 4096];
    outcall_answered_headers answer = content_bind_audit_fixture.reply;
    uint32_t tail_bytes = content_bind_audit_fixture.inline_len;
    uint32_t total = (uint32_t)sizeof answer;
    if (answer.in_blob == 0u) {
        answer.body_bytes = tail_bytes;
        total += tail_bytes;
    }
    if (total > sizeof buffer) {
        CHECK(test, false);
        return;
    }
    memcpy(buffer, &answer, sizeof answer);
    if (tail_bytes > 0u) memcpy(buffer + sizeof answer, content_bind_audit_fixture.inline_bytes, tail_bytes);
    CHECK_EQ_I64(test, evtest_kit_step(&content_bind_audit_fixture.kit,
        &(evtest_event){WORK_OUTCALL_ANSWERED_HEADERS, total, buffer, 4000000, true}), EVTEST_OK);
}

void content_bind_audit_load_result(ctest_t *test) {
    const unsigned char *ptr = NULL;
    ev_head head;
    memset(&content_bind_audit_fixture.result, 0, sizeof content_bind_audit_fixture.result);
    memset(&content_bind_audit_fixture.done_arg, 0, sizeof content_bind_audit_fixture.done_arg);
    CHECK(test, content_bind_audit_find_kind(WORK_OUTCALL_RESULT, &head, &ptr));
    if (ptr == NULL) return;
    memcpy(&content_bind_audit_fixture.result, ptr, sizeof content_bind_audit_fixture.result);
    memcpy(&content_bind_audit_fixture.done_arg, content_bind_audit_fixture.result.done_arg,
           sizeof content_bind_audit_fixture.done_arg);
}

void content_bind_audit_done(ctest_t *test) {
    outcall_done done = {.service = 2u, .operation = 1u, .call = 1u, .outcome = OUTCALL_OUTCOME_OK, .http_status = 200u};
    memcpy(done.done_arg, content_bind_audit_fixture.result.done_arg, sizeof done.done_arg);
    CHECK_EQ_I64(test, evtest_kit_step(&content_bind_audit_fixture.kit,
        &(evtest_event){WORK_OUTCALL_DONE, sizeof done, &done, 4000000, true}), EVTEST_OK);
}

void content_bind_audit_check_fail_detail(ctest_t *test, uint8_t expected_code, uint8_t expected_slot) {
    const unsigned char *ptr = NULL;
    ev_head head;
    work_club_fail_detail detail;
    work_content_failed failed;
    CHECK(test, content_bind_audit_find_kind(WORK_CLUB_FAIL_DETAIL, &head, &ptr));
    if (ptr == NULL) return;
    memcpy(&detail, ptr, sizeof detail);
    CHECK_EQ_U64(test, detail.fail_code, expected_code);
    CHECK_EQ_U64(test, detail.blob_slot, expected_slot);
    CHECK(test, content_bind_audit_find_kind(WORK_CONTENT_FAILED, &head, &ptr));
    if (ptr == NULL) return;
    memcpy(&failed, ptr, sizeof failed);
    CHECK_EQ_U64(test, failed.fail_code, expected_code);
    CHECK_EQ_U64(test, failed.blob_slot, expected_slot);
}

void content_bind_audit_check_idle(ctest_t *test) {
    const content_bind_state *state = &content_bind_audit_fixture.state;
    CHECK(test, !cbind_has_job(state));
    CHECK_EQ_U64(test, cbind_phase(state), CBIND_PHASE_IDLE);
    CHECK_EQ_U64(test, cbind_fetch_slot(state), 0u);
    CHECK_EQ_U64(test, state->call_in_flight, 0u);
    CHECK_EQ_U64(test, state->active_go_seq, 0u);
}

void content_bind_audit_expect_fail(ctest_t *test, uint8_t expected_code, uint8_t expected_slot) {
    content_bind_audit_step_reply(test);
    content_bind_audit_expect_count(test, WORK_OUTCALL_RESULT, 1u);
    content_bind_audit_expect_count(test, WORK_CONTENT_BOUND, 0u);
    content_bind_audit_expect_count(test, WORK_CLUB_FAIL_DETAIL, 0u);
    content_bind_audit_load_result(test);
    CHECK_EQ_U64(test, content_bind_audit_fixture.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, content_bind_audit_fixture.done_arg.fail_code, expected_code);
    CHECK_EQ_U64(test, content_bind_audit_fixture.done_arg.blob_slot, expected_slot);
    content_bind_audit_done(test);
    content_bind_audit_expect_count(test, WORK_CLUB_FAIL_DETAIL, 1u);
    content_bind_audit_expect_count(test, WORK_CONTENT_FAILED, 1u);
    content_bind_audit_expect_count(test, WORK_MEDIA_STAGE_WANTED, 0u);
    content_bind_audit_expect_count(test, WORK_RUN_WANTED, 0u);
    content_bind_audit_check_fail_detail(test, expected_code, expected_slot);
    content_bind_audit_check_idle(test);
}

void content_bind_audit_run_envelope(ctest_t *test, const char *envelope, uint8_t expected_code) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_reply_envelope(envelope, strlen(envelope));
    content_bind_audit_expect_fail(test, expected_code, 0u);
}

void content_bind_audit_run_outcome(ctest_t *test, uint8_t outcome, uint16_t status, uint8_t expected_code) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_default_reply();
    content_bind_audit_fixture.reply.outcome = outcome;
    content_bind_audit_fixture.reply.status = status;
    content_bind_audit_expect_fail(test, expected_code, 0u);
}

void content_bind_audit_check_job_fail(ctest_t *test, uint8_t expected_code, uint8_t expected_slot) {
    const unsigned char *ptr = NULL;
    ev_head head;
    work_club_fail_detail detail;
    work_content_failed failed;
    content_bind_audit_expect_count(test, WORK_CLUB_FAIL_DETAIL, 1u);
    content_bind_audit_expect_count(test, WORK_CONTENT_FAILED, 1u);
    content_bind_audit_expect_count(test, WORK_OUTCALL_WANT, 0u);
    content_bind_audit_expect_count(test, WORK_OUTCALL_REQUEST_HEADERS, 0u);
    content_bind_audit_expect_count(test, WORK_CONTENT_BOUND, 0u);
    CHECK(test, content_bind_audit_find_kind(WORK_CLUB_FAIL_DETAIL, &head, &ptr));
    if (ptr == NULL) return;
    memcpy(&detail, ptr, sizeof detail);
    CHECK_EQ_U64(test, detail.fail_code, expected_code);
    CHECK_EQ_U64(test, detail.blob_slot, expected_slot);
    CHECK(test, content_bind_audit_find_kind(WORK_CONTENT_FAILED, &head, &ptr));
    if (ptr == NULL) return;
    memcpy(&failed, ptr, sizeof failed);
    CHECK_EQ_U64(test, failed.fail_code, expected_code);
    CHECK_EQ_U64(test, failed.blob_slot, expected_slot);
    content_bind_audit_check_idle(test);
}

void content_bind_audit_open_image_staged(ctest_t *test) {
    static const char envelope[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\","
        "\"text\":\"A\"}],\"isError\":false}}";
    static const char image_bytes[] = "A";
    work_club_job_content job;
    work_club_image_ref image = {.byte_len = 1u};
    content_bind_audit_seed_job(&job, 0u);
    job.has_text_blob = 0u;
    job.image_count = 1u;
    CHECK(test, sha256_of(image_bytes, 1u, image.blob_hash));
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_step_job(test, &job, &image);
    content_bind_audit_wait(test);
    content_bind_audit_reply_envelope(envelope, sizeof envelope - 1u);
    content_bind_audit_step_reply(test);
    content_bind_audit_load_result(test);
    content_bind_audit_done(test);
}

bool content_bind_audit_contains(const unsigned char *body, uint32_t body_len, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || needle_len > body_len) return false;
    for (uint32_t position = 0u; position + needle_len <= body_len; position++) {
        if (memcmp(body + position, needle, needle_len) == 0) return true;
    }
    return false;
}

bool content_bind_audit_contains_argument(const unsigned char *body, uint32_t body_len,
                                          const char *name, const char *value) {
    size_t name_len = strlen(name);
    size_t value_len = strlen(value);
    char needle[160];
    if (name_len + value_len + 5u > sizeof needle) return false;
    needle[0] = '"';
    memcpy(needle + 1u, name, name_len);
    needle[1u + name_len] = '"';
    needle[2u + name_len] = ':';
    needle[3u + name_len] = '"';
    memcpy(needle + 4u + name_len, value, value_len);
    needle[4u + name_len + value_len] = '"';
    needle[5u + name_len + value_len] = '\0';
    return content_bind_audit_contains(body, body_len, needle);
}
