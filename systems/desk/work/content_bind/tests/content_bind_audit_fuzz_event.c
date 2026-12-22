#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/content_bind/content_bind.h"

static evtest_kit content_bind_audit_fuzz_kit;
static content_bind_state content_bind_audit_fuzz_state;
static ev_instance content_bind_audit_fuzz_inst;
static ev_subsystem content_bind_audit_fuzz_subsys;
static _Alignas(8) unsigned char content_bind_audit_fuzz_area[131072];
static _Alignas(8) unsigned char content_bind_audit_fuzz_scratch[CBIND_SCRATCH_BYTES];
static _Alignas(8) unsigned char content_bind_audit_fuzz_journal[131072];
static unsigned char content_bind_audit_fuzz_blob_buffer[4096];
static uint32_t content_bind_audit_fuzz_blob_len;
static uint8_t content_bind_audit_fuzz_blob_present;

static uint32_t content_bind_audit_fuzz_event_size32(size_t value) {
    if (value > UINT32_MAX) return 0u;
    return (uint32_t)value;
}

static void content_bind_audit_fuzz_bytes(void *out, size_t count, const uint8_t *data, size_t size) {
    unsigned char *bytes = out;
    for (size_t index = 0u; index < count; index++) {
        bytes[index] = size > 0u ? data[index % size] : 0u;
    }
}

static const unsigned char *content_bind_audit_fuzz_blob_fn(void *context, const unsigned char *hash, uint32_t *bytes) {
    const void *result = NULL;
    (void)context;
    (void)hash;
    if (content_bind_audit_fuzz_blob_present == 0u) {
        *bytes = 0u;
        return NULL;
    }
    *bytes = content_bind_audit_fuzz_blob_len;
    result = content_bind_audit_fuzz_blob_buffer;
    return result;
}

static const ev_bind content_bind_audit_fuzz_binds[] = {
    {0, WORK_CLOCK_TICK}, {1, WORK_CLOCK_WAKE}, {2, WORK_OUTCALL_WANT}, {3, WORK_OUTCALL_GO},
    {4, WORK_OUTCALL_RESULT}, {5, WORK_OUTCALL_DONE}, {6, WORK_OUTCALL_REQUEST_HEADERS},
    {7, WORK_OUTCALL_ANSWERED_HEADERS}, {8, EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0},
    {9, EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1}, {10, EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2}
};

static const ev_kind_ref content_bind_audit_fuzz_inputs[] = {
    {WORK_CLUB_CONFIG_SET, &work_club_config_set_entry},
    {WORK_CLUB_JOB_CONTENT, &work_club_job_content_entry},
    {WORK_OUTCALL_GO, &outcall_go_entry},
    {WORK_OUTCALL_ANSWERED_HEADERS, &outcall_answered_headers_entry},
    {WORK_OUTCALL_DONE, &outcall_done_entry},
    {WORK_MEDIA_STAGED, &work_media_staged_entry},
    {WORK_CLOCK_TICK, &clock_tick_entry}
};

static bool content_bind_audit_fuzz_event_open(void) {
    evwire_report report;
    evtest_config config;
    evtest_kit_config extra;
    memset(&content_bind_audit_fuzz_state, 0, sizeof content_bind_audit_fuzz_state);
    content_bind_audit_fuzz_inst = (ev_instance){
        .module = &content_bind_module, .state = &content_bind_audit_fuzz_state,
        .state_bytes = sizeof content_bind_audit_fuzz_state, .binds = content_bind_audit_fuzz_binds, .bind_count = 11};
    content_bind_audit_fuzz_subsys = (ev_subsystem){
        .name = "work", .catalog = &work_catalog, .instances = &content_bind_audit_fuzz_inst, .instance_count = 1};
    config = (evtest_config){
        .system_name = "desk", .subsystem = &content_bind_audit_fuzz_subsys, .module = "work.content_bind",
        .system_number = 8u, .area = content_bind_audit_fuzz_area, .area_bytes = sizeof content_bind_audit_fuzz_area,
        .scratch = content_bind_audit_fuzz_scratch, .scratch_bytes = sizeof content_bind_audit_fuzz_scratch};
    extra = (evtest_kit_config){
        .journal = content_bind_audit_fuzz_journal, .journal_bytes = sizeof content_bind_audit_fuzz_journal,
        .step_bytes = 32768u, .inputs = content_bind_audit_fuzz_inputs,
        .input_count = sizeof content_bind_audit_fuzz_inputs / sizeof content_bind_audit_fuzz_inputs[0],
        .blobs = content_bind_audit_fuzz_blob_fn, .blob_context = NULL};
    return evtest_kit_open(&content_bind_audit_fuzz_kit, &config, &extra, &report) == EVTEST_OK;
}

static void content_bind_audit_fuzz_seed_config(uint8_t control) {
    static const char host[] = "club.example";
    static const char path[] = "/mcp";
    static const char secret[] = "DESK_CLUB_TOKEN";
    memcpy(content_bind_audit_fuzz_state.config.host, host, sizeof host - 1u);
    memcpy(content_bind_audit_fuzz_state.config.path, path, sizeof path - 1u);
    memcpy(content_bind_audit_fuzz_state.config.secret_name, secret, sizeof secret - 1u);
    content_bind_audit_fuzz_state.config.host_bytes = 12u;
    content_bind_audit_fuzz_state.config.path_bytes = 4u;
    content_bind_audit_fuzz_state.config.secret_name_bytes = 15u;
    content_bind_audit_fuzz_state.config.budget_ms = 5000u;
    content_bind_audit_fuzz_state.config.configured = (control & 1u) != 0u ? 1u : 0u;
}

static void content_bind_audit_fuzz_seed_state(const uint8_t *data, size_t size, uint8_t control) {
    memset(&content_bind_audit_fuzz_state, 0, sizeof content_bind_audit_fuzz_state);
    content_bind_audit_fuzz_seed_config(control);
    content_bind_audit_fuzz_state.has_job = (control & 2u) != 0u ? 1u : 0u;
    content_bind_audit_fuzz_state.phase = (control & 4u) != 0u ? CBIND_PHASE_STAGING : CBIND_PHASE_FETCHING;
    content_bind_audit_fuzz_state.fetch_slot = (uint8_t)(control % 3u);
    content_bind_audit_fuzz_state.call_in_flight = (control & 8u) != 0u ? 1u : 0u;
    content_bind_audit_fuzz_state.active_go_seq = 7u;
    content_bind_audit_fuzz_state.active_call = 1u;
    content_bind_audit_fuzz_state.next_call = 1u;
    content_bind_audit_fuzz_state.job.lease_seq = 9u;
    content_bind_audit_fuzz_state.job.site_id = 3u;
    content_bind_audit_fuzz_state.job.flags = (uint8_t)(control & 3u);
    content_bind_audit_fuzz_state.job.has_text_blob = (control & 16u) != 0u ? 1u : 0u;
    content_bind_audit_fuzz_state.job.image_count = (uint8_t)(control % 5u);
    content_bind_audit_fuzz_state.job.text_bytes = (uint32_t)control * 64u;
    content_bind_audit_fuzz_bytes(content_bind_audit_fuzz_state.job.job_id, WORK_CONTENT_ID_BYTES, data, size);
    content_bind_audit_fuzz_bytes(content_bind_audit_fuzz_state.job.pub_id, WORK_CONTENT_ID_BYTES, data, size);
    content_bind_audit_fuzz_bytes(content_bind_audit_fuzz_state.job.text_blob_hash, WORK_CONTENT_HASH_BYTES, data, size);
    content_bind_audit_fuzz_bytes(content_bind_audit_fuzz_state.job.images, sizeof content_bind_audit_fuzz_state.job.images,
                                  data, size);
}

static void content_bind_audit_fuzz_shape_state(uint8_t mode, uint8_t control) {
    if (mode == 0u || mode == 1u) {
        content_bind_audit_fuzz_state.has_job = 0u;
    } else if (mode == 3u) {
        content_bind_audit_fuzz_state.has_job = 1u;
        content_bind_audit_fuzz_state.phase = CBIND_PHASE_FETCHING;
        content_bind_audit_fuzz_state.call_in_flight = 1u;
        content_bind_audit_fuzz_state.active_go_seq = 7u;
        content_bind_audit_fuzz_state.fetch_slot = (uint8_t)(control % 3u);
    } else if (mode == 4u) {
        content_bind_audit_fuzz_state.has_job = 1u;
        content_bind_audit_fuzz_state.phase = CBIND_PHASE_FETCHING;
        content_bind_audit_fuzz_state.call_in_flight = 1u;
        content_bind_audit_fuzz_state.active_call = 1u;
        content_bind_audit_fuzz_state.fetch_slot = (uint8_t)(control % 3u);
        content_bind_audit_fuzz_state.job.image_count = (uint8_t)(control % 5u);
    } else if (mode == 5u) {
        content_bind_audit_fuzz_state.has_job = 1u;
        content_bind_audit_fuzz_state.phase = CBIND_PHASE_STAGING;
        content_bind_audit_fuzz_state.job.image_count = (uint8_t)(control % 4u) + 1u;
    }
}

static void content_bind_audit_fuzz_job_event(const uint8_t *data, size_t size, uint8_t control) {
    static unsigned char buffer[sizeof(work_club_job_content) + WORK_CONTENT_IMAGES_MAX * WORK_CLUB_IMAGE_REF_BYTES];
    work_club_job_content job;
    uint32_t tail_bytes;
    uint32_t total;
    content_bind_audit_fuzz_bytes(&job, sizeof job, data, size);
    job.image_count = (uint8_t)(control % 5u);
    tail_bytes = (uint32_t)job.image_count * WORK_CLUB_IMAGE_REF_BYTES;
    total = (uint32_t)sizeof job + tail_bytes;
    memcpy(buffer, &job, sizeof job);
    content_bind_audit_fuzz_bytes(buffer + sizeof job, tail_bytes, data, size);
    (void)evtest_kit_step(&content_bind_audit_fuzz_kit,
        &(evtest_event){WORK_CLUB_JOB_CONTENT, total, buffer, 2000000, true});
}

static void content_bind_audit_fuzz_config_event(const uint8_t *data, size_t size, uint8_t control) {
    static unsigned char buffer[sizeof(work_club_config_set) + WORK_CLUB_CONFIG_TAIL_MAX];
    work_club_config_set header = {0};
    uint32_t tail_bytes;
    uint32_t total;
    header.host_bytes = (uint16_t)(control % 255u);
    header.path_bytes = (uint16_t)((control * 3u) % 65u);
    header.secret_name_bytes = (uint16_t)((control * 5u) % 65u);
    header.budget_ms = 5000u;
    tail_bytes = (uint32_t)header.host_bytes + header.path_bytes + header.secret_name_bytes;
    total = (uint32_t)sizeof header + tail_bytes;
    memcpy(buffer, &header, sizeof header);
    content_bind_audit_fuzz_bytes(buffer + sizeof header, tail_bytes, data, size);
    (void)evtest_kit_fold(&content_bind_audit_fuzz_kit,
        &(evtest_event){WORK_CLUB_CONFIG_SET, total, buffer, 1000000, true});
}

static void content_bind_audit_fuzz_go_event(uint8_t control) {
    outcall_go event = {.starts = 1u, .call = 1u, .service = (uint16_t)(control % 3u),
                        .operation = (uint16_t)(control % 4u), .budget_ms = 5000u, .attempt = 1u};
    (void)evtest_kit_step(&content_bind_audit_fuzz_kit,
        &(evtest_event){WORK_OUTCALL_GO, sizeof event, &event, 3000000, true});
}

static void content_bind_audit_fuzz_answer_event(const uint8_t *data, size_t size, uint8_t control) {
    static unsigned char buffer[sizeof(outcall_answered_headers) + 2048];
    outcall_answered_headers answer = {0};
    uint32_t body_len = content_bind_audit_fuzz_event_size32(size > 2048u ? 2048u : size);
    uint32_t total;
    answer.go_seq = (control & 1u) != 0u ? 7u : 99u;
    answer.status = (uint16_t)((control * 13u) % 600u);
    answer.outcome = (uint8_t)(control % 12u);
    answer.in_blob = (control & 2u) != 0u ? 1u : 0u;
    answer.exchanged = 1u;
    content_bind_audit_fuzz_bytes(answer.blob_hash, 32u, data, size);
    content_bind_audit_fuzz_blob_present = (control & 4u) != 0u ? 1u : 0u;
    content_bind_audit_fuzz_blob_len = body_len;
    content_bind_audit_fuzz_bytes(content_bind_audit_fuzz_blob_buffer, body_len, data, size);
    if (answer.in_blob == 0u) answer.body_bytes = body_len;
    total = (uint32_t)sizeof answer + (answer.in_blob == 0u ? body_len : 0u);
    memcpy(buffer, &answer, sizeof answer);
    if (answer.in_blob == 0u) memcpy(buffer + sizeof answer, content_bind_audit_fuzz_blob_buffer, body_len);
    (void)evtest_kit_step(&content_bind_audit_fuzz_kit,
        &(evtest_event){WORK_OUTCALL_ANSWERED_HEADERS, total, buffer, 4000000, true});
}

static void content_bind_audit_fuzz_done_event(const uint8_t *data, size_t size, uint8_t control) {
    outcall_done done = {.call = (control & 1u) != 0u ? 1u : 2u, .service = (control & 2u) != 0u ? 2u : 3u,
                         .operation = 1u, .outcome = (uint8_t)(control % 4u), .http_status = 200u};
    content_bind_audit_fuzz_bytes(done.done_arg, sizeof done.done_arg, data, size);
    (void)evtest_kit_step(&content_bind_audit_fuzz_kit,
        &(evtest_event){WORK_OUTCALL_DONE, sizeof done, &done, 4000000, true});
}

static void content_bind_audit_fuzz_stage_event(const uint8_t *data, size_t size, uint8_t control) {
    work_media_staged staged = {.lease_seq = (control & 4u) != 0u ? 9u : 10u,
                                .succeeded = (control & 1u) != 0u ? 1u : 0u,
                                .image_count = (uint8_t)(control % 5u), .reason = (uint8_t)(control % 6u)};
    memcpy(staged.job_id, content_bind_audit_fuzz_state.job.job_id, WORK_CONTENT_ID_BYTES);
    if ((control & 8u) != 0u) content_bind_audit_fuzz_bytes(staged.job_id, WORK_CONTENT_ID_BYTES, data, size);
    (void)evtest_kit_step(&content_bind_audit_fuzz_kit,
        &(evtest_event){WORK_MEDIA_STAGED, sizeof staged, &staged, 5000000, true});
}

static void content_bind_audit_fuzz_tick_event(uint8_t control) {
    clock_tick tick = {.missed = (uint32_t)control};
    (void)evtest_kit_step(&content_bind_audit_fuzz_kit,
        &(evtest_event){WORK_CLOCK_TICK, sizeof tick, &tick, 3000000, true});
}

void content_bind_audit_fuzz_event(const uint8_t *data, size_t size, uint8_t control) {
    uint8_t mode = control % 7u;
    if (!content_bind_audit_fuzz_event_open()) return;
    content_bind_audit_fuzz_seed_state(data, size, control);
    content_bind_audit_fuzz_shape_state(mode, control);
    if (evtest_kit_preset(&content_bind_audit_fuzz_kit, "work.content_bind",
                          &content_bind_audit_fuzz_state, sizeof content_bind_audit_fuzz_state) != EVTEST_OK) return;
    if (mode == 0u) content_bind_audit_fuzz_job_event(data, size, control);
    else if (mode == 1u) content_bind_audit_fuzz_config_event(data, size, control);
    else if (mode == 2u) content_bind_audit_fuzz_go_event(control);
    else if (mode == 3u) content_bind_audit_fuzz_answer_event(data, size, control);
    else if (mode == 4u) content_bind_audit_fuzz_done_event(data, size, control);
    else if (mode == 5u) content_bind_audit_fuzz_stage_event(data, size, control);
    else content_bind_audit_fuzz_tick_event(control);
}
