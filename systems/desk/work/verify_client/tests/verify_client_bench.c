#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "systems/desk/work/verify_client/tests/verify_client_bench.h"

static const ev_entry *const verify_client_bench_foreign_entries[] = {
    &guest_console_unlocked_entry,
};

static const ev_catalog verify_client_bench_foreign = {
    .name = "desk.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = verify_client_bench_foreign_entries,
    .entry_count = sizeof verify_client_bench_foreign_entries / sizeof verify_client_bench_foreign_entries[0],
};

static const ev_bind verify_client_bench_outcall_binds[] = {
    {0, WORK_OUTCALL_WANT},
    {1, WORK_OUTCALL_GO},
    {2, WORK_OUTCALL_RESULT},
    {3, WORK_OUTCALL_DONE},
    {4, WORK_CLOCK_TICK},
    {5, WORK_IO_BLOB_STORED},
    {6, WORK_CLOCK_WAKE},
};

static const ev_kind_ref verify_client_bench_inputs[] = {
    {WORK_VERIFY_ASKED, &work_verify_asked_entry},
    {WORK_PREVIEW_ASKED, &work_preview_asked_entry},
    {WORK_VERIFY_TIMEOUT_SET, &work_verify_timeout_set_entry},
    {WORK_CLOCK_TICK, &clock_tick_entry},
    {WORK_OUTCALL_ANSWERED_BLOBS, &outcall_answered_blobs_entry},
    {WORK_SCREEN_CHECKS_LOADED, &work_screen_checks_loaded_entry},
    {WORK_CONTROL_CHECKS_LOADED, &work_control_checks_loaded_entry},
    {WORK_RUN_STARTED, &work_run_started_entry},
    {WORK_FRAMECHECK_DONE, &framecheck_done_entry},
    {WORK_GUEST_SCREEN_FRAME, &work_guest_screen_frame_entry},
    {WORK_PLAYBOOK_LOADED, &work_playbook_loaded_entry},
    {WORK_GUEST_LANDMARK_WANTED, &work_guest_landmark_wanted_entry},
    {WORK_VERIFY_REPLIED, &work_verify_replied_entry},
    {WORK_GUEST_CONSOLE_LOCKED, &work_guest_console_locked_entry},
    {VERIFY_CLIENT_BENCH_FOREIGN_UNLOCK, &guest_console_unlocked_entry},
    {WORK_GUEST_SCREEN_REFUSED, &work_guest_screen_refused_entry},
    {WORK_TICK, &work_tick_entry},
};

static const unsigned char *verify_client_bench_blob_lookup(void *context, const unsigned char *hash,
                                                            uint32_t *bytes) {
    verify_client_bench *bench = context;
    if (bench == NULL || hash == NULL || bytes == NULL) return NULL;
    for (uint32_t index = 0u; index < VERIFY_CLIENT_BENCH_BLOB_SLOTS; index++) {
        const verify_client_bench_blob *blob = &bench->blobs[index];
        if (blob->used == 0u || memcmp(blob->hash, hash, WORK_HASH_BYTES) != 0) continue;
        *bytes = blob->bytes;
        return blob->data;
    }
    *bytes = 0u;
    return NULL;
}

static void verify_client_bench_set_instances(verify_client_bench *bench, const verify_client_codec *codec) {
    bench->client_initial.codec = codec;
    bench->outcall_initial.blobs.system = VERIFY_CLIENT_BENCH_SYSTEM;
    bench->instances[0] = (ev_instance){.module = &verify_client_module, .state = &bench->client_state,
                                        .initial = &bench->client_initial, .state_bytes = sizeof bench->client_state};
    bench->instances[1] = (ev_instance){.module = &outcall_module, .state = &bench->outcall_state,
                                        .initial = &bench->outcall_initial, .state_bytes = sizeof bench->outcall_state,
                                        .binds = verify_client_bench_outcall_binds,
                                        .bind_count = sizeof verify_client_bench_outcall_binds /
                                                      sizeof verify_client_bench_outcall_binds[0]};
    bench->subsystem = (ev_subsystem){.name = "work", .catalog = &work_catalog, .instances = bench->instances,
                                      .instance_count = 2u};
}

static evtest_config verify_client_bench_config_of(verify_client_bench *bench) {
    return (evtest_config){.system_name = "desk", .subsystem = &bench->subsystem, .module = "work.verify_client",
                           .foreign = &verify_client_bench_foreign,
                           .area = bench->area, .area_bytes = sizeof bench->area,
                           .scratch = bench->scratch, .scratch_bytes = sizeof bench->scratch,
                           .system_number = VERIFY_CLIENT_BENCH_SYSTEM};
}

static evtest_kit_config verify_client_bench_extra_of(verify_client_bench *bench) {
    return (evtest_kit_config){.journal = bench->journal, .journal_bytes = sizeof bench->journal,
                               .step_bytes = VERIFY_CLIENT_BENCH_STEP_BYTES, .inputs = verify_client_bench_inputs,
                               .input_count = sizeof verify_client_bench_inputs / sizeof verify_client_bench_inputs[0],
                               .blobs = verify_client_bench_blob_lookup, .blob_context = bench};
}

bool verify_client_bench_open(verify_client_bench *bench, const verify_client_codec *codec) {
    evtest_config config;
    evtest_kit_config extra;
    memset(bench, 0, sizeof *bench);
    bench->time_us = INT64_C(1700000000000000);
    verify_client_bench_set_instances(bench, codec);
    config = verify_client_bench_config_of(bench);
    extra = verify_client_bench_extra_of(bench);
    return evtest_kit_open(&bench->kit, &config, &extra, NULL) == EVTEST_OK;
}

bool verify_client_bench_step(verify_client_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench->time_us, .stored = true};
    return evtest_kit_step(&bench->kit, &event) == EVTEST_OK;
}

void verify_client_bench_fill(uint8_t *dest, uint32_t count, uint8_t seed) {
    for (uint32_t index = 0u; index < count; index++) {
        uint32_t value = ((uint32_t)seed + index) & 0xFFu;
        memcpy(&dest[index], &value, 1u);
    }
}

void verify_client_bench_add_blob(verify_client_bench *bench, const void *data, uint32_t len,
                                  uint8_t out_hash[WORK_HASH_BYTES]) {
    uint8_t digest[WORK_HASH_BYTES];
    if (len > VERIFY_CLIENT_BENCH_BLOB_BYTES || !sha256_of(data, len, digest)) return;
    for (uint32_t index = 0u; index < VERIFY_CLIENT_BENCH_BLOB_SLOTS; index++) {
        verify_client_bench_blob *blob = &bench->blobs[index];
        if (blob->used != 0u && memcmp(blob->hash, digest, WORK_HASH_BYTES) != 0) continue;
        blob->used = 1u;
        blob->bytes = len;
        memcpy(blob->hash, digest, WORK_HASH_BYTES);
        if (len > 0u) memcpy(blob->data, data, len);
        memcpy(out_hash, digest, WORK_HASH_BYTES);
        return;
    }
}

bool verify_client_bench_ask(verify_client_bench *bench, const verify_client_bench_ask_spec *spec) {
    work_verify_asked event = {0};
    memcpy(event.frame_hash, spec->frame_hash, WORK_HASH_BYTES);
    event.run_id = spec->run_id;
    event.step_index = spec->step_index;
    event.question_code = spec->question_code;
    return verify_client_bench_step(bench, WORK_VERIFY_ASKED, &event, sizeof event);
}

bool verify_client_bench_preview(verify_client_bench *bench, const verify_client_bench_ask_spec *spec) {
    work_preview_asked event = {0};
    memcpy(event.frame_hash, spec->frame_hash, WORK_HASH_BYTES);
    memcpy(event.field_hash, spec->field_hash, WORK_HASH_BYTES);
    event.run_id = spec->run_id;
    event.step_index = spec->step_index;
    event.question_code = spec->question_code;
    event.field_code = spec->field_code;
    return verify_client_bench_step(bench, WORK_PREVIEW_ASKED, &event, sizeof event);
}

bool verify_client_bench_timeout_set(verify_client_bench *bench, uint32_t timeout_ticks) {
    work_verify_timeout_set event = {.timeout_ticks = timeout_ticks};
    return verify_client_bench_step(bench, WORK_VERIFY_TIMEOUT_SET, &event, sizeof event);
}

bool verify_client_bench_tick(verify_client_bench *bench, uint32_t missed) {
    clock_tick event = {.missed = missed};
    bench->time_us += (int64_t)(1u + missed) * INT64_C(1000000);
    return verify_client_bench_step(bench, WORK_CLOCK_TICK, &event, sizeof event);
}

bool verify_client_bench_answered(verify_client_bench *bench, const verify_client_bench_answer_spec *spec) {
    outcall_answered_blobs event = {.go_seq = spec->go_seq, .status = spec->status, .outcome = spec->outcome,
                                    .in_blob = spec->in_blob ? 1u : 0u, .exchanged = spec->exchanged};
    uint32_t body_len = spec->body_len;
    if (body_len > VERIFY_CLIENT_BENCH_BLOB_BYTES || (spec->body == NULL && body_len > 0u)) return false;
    if (spec->in_blob) {
        verify_client_bench_add_blob(bench, spec->body, body_len, event.blob_hash);
        return verify_client_bench_step(bench, WORK_OUTCALL_ANSWERED_BLOBS, &event, sizeof event);
    }
    if ((size_t)OUTCALL_ANSWERED_BLOBS_BYTES + body_len > sizeof bench->answer) return false;
    event.body_bytes = body_len;
    memcpy(bench->answer, &event, OUTCALL_ANSWERED_BLOBS_BYTES);
    if (body_len > 0u) memcpy(bench->answer + OUTCALL_ANSWERED_BLOBS_BYTES, spec->body, body_len);
    return verify_client_bench_step(bench, WORK_OUTCALL_ANSWERED_BLOBS, bench->answer,
                                    OUTCALL_ANSWERED_BLOBS_BYTES + body_len);
}

bool verify_client_bench_restart(verify_client_bench *bench, uint64_t starts) {
    if (evtest_kit_refold(&bench->kit) != EVTEST_OK) return false;
    return evtest_kit_start(&bench->kit, starts, bench->time_us) == EVTEST_OK;
}

bool verify_client_bench_refold(verify_client_bench *bench) {
    return evtest_kit_refold(&bench->kit) == EVTEST_OK;
}

bool verify_client_bench_screen_checks(verify_client_bench *bench, const uint8_t playbook_hash[WORK_HASH_BYTES],
                                       const work_screen_check *records, uint16_t count) {
    work_screen_checks_loaded header = {0};
    uint32_t bytes;
    if (bench == NULL || playbook_hash == NULL || records == NULL) return false;
    if (count == 0u || count > WORK_SCREEN_CHECKS_MAX) return false;
    memcpy(header.playbook_hash, playbook_hash, WORK_HASH_BYTES);
    header.record_count = count;
    bytes = WORK_SCREEN_CHECKS_LOADED_BYTES + (uint32_t)count * WORK_SCREEN_CHECK_BYTES;
    memcpy(bench->pack, &header, sizeof header);
    memcpy(bench->pack + sizeof header, records, (size_t)count * WORK_SCREEN_CHECK_BYTES);
    return verify_client_bench_step(bench, WORK_SCREEN_CHECKS_LOADED, bench->pack, bytes);
}

bool verify_client_bench_control_checks(verify_client_bench *bench, const uint8_t playbook_hash[WORK_HASH_BYTES],
                                        const work_control_check *records, uint16_t count) {
    work_control_checks_loaded header = {0};
    uint32_t bytes;
    if (bench == NULL || playbook_hash == NULL || records == NULL) return false;
    if (count == 0u || count > WORK_CONTROL_CHECKS_MAX) return false;
    memcpy(header.playbook_hash, playbook_hash, WORK_HASH_BYTES);
    header.record_count = count;
    bytes = WORK_CONTROL_CHECKS_LOADED_BYTES + (uint32_t)count * WORK_CONTROL_CHECK_BYTES;
    if (bytes > sizeof bench->pack) return false;
    memcpy(bench->pack, &header, sizeof header);
    memcpy(bench->pack + sizeof header, records, (size_t)count * WORK_CONTROL_CHECK_BYTES);
    return verify_client_bench_step(bench, WORK_CONTROL_CHECKS_LOADED, bench->pack, bytes);
}

bool verify_client_bench_playbook_loaded(verify_client_bench *bench, const uint8_t playbook_hash[WORK_HASH_BYTES],
                                         const work_step *steps, uint16_t count) {
    work_playbook_loaded header = {0};
    uint32_t bytes;
    if (bench == NULL || playbook_hash == NULL || steps == NULL) return false;
    if (count == 0u || count > WORK_STEPS_MAX) return false;
    memcpy(header.playbook_hash, playbook_hash, WORK_HASH_BYTES);
    header.wait_budget_ticks = 100u;
    header.step_cap = count;
    header.step_count = count;
    header.gate_step = 0u;
    bytes = WORK_PLAYBOOK_LOADED_BYTES + (uint32_t)count * WORK_STEP_BYTES;
    if (bytes > sizeof bench->pack) return false;
    memcpy(bench->pack, &header, sizeof header);
    memcpy(bench->pack + sizeof header, steps, (size_t)count * WORK_STEP_BYTES);
    return verify_client_bench_step(bench, WORK_PLAYBOOK_LOADED, bench->pack, bytes);
}

bool verify_client_bench_landmark_wanted(verify_client_bench *bench, uint64_t check_id, uint16_t site_id,
                                         const uint8_t playbook_hash[WORK_HASH_BYTES]) {
    work_guest_landmark_wanted event = {0};
    if (bench == NULL || playbook_hash == NULL) return false;
    event.check_id = check_id;
    event.landmark_code = 1u;
    event.site_id = site_id;
    memcpy(event.playbook_hash, playbook_hash, WORK_HASH_BYTES);
    return verify_client_bench_step(bench, WORK_GUEST_LANDMARK_WANTED, &event, sizeof event);
}

bool verify_client_bench_landmark_replied(verify_client_bench *bench, const uint8_t frame_hash[WORK_HASH_BYTES],
                                          uint16_t step_index, uint8_t answer_code) {
    work_verify_replied event = {0};
    if (bench == NULL || frame_hash == NULL) return false;
    memcpy(event.frame_hash, frame_hash, WORK_HASH_BYTES);
    event.run_id = WORK_LANDMARK_RUN_ID;
    event.step_index = step_index;
    event.question_code = WORK_QID_SESSION_ALIVE;
    event.question_kind = WORK_QKIND_LANDMARK;
    event.answer_code = answer_code;
    return verify_client_bench_step(bench, WORK_VERIFY_REPLIED, &event, sizeof event);
}

bool verify_client_bench_console_locked(verify_client_bench *bench) {
    work_guest_console_locked event = {0};
    if (bench == NULL) return false;
    return verify_client_bench_step(bench, WORK_GUEST_CONSOLE_LOCKED, &event, sizeof event);
}

bool verify_client_bench_console_unlocked(verify_client_bench *bench) {
    guest_console_unlocked event = {0};
    if (bench == NULL) return false;
    return verify_client_bench_step(bench, VERIFY_CLIENT_BENCH_FOREIGN_UNLOCK, &event, sizeof event);
}

bool verify_client_bench_screen_refused(verify_client_bench *bench) {
    work_guest_screen_refused event = {0};
    if (bench == NULL) return false;
    return verify_client_bench_step(bench, WORK_GUEST_SCREEN_REFUSED, &event, sizeof event);
}

bool verify_client_bench_work_tick(verify_client_bench *bench, uint32_t count) {
    work_tick event = {.count = count};
    if (bench == NULL) return false;
    return verify_client_bench_step(bench, WORK_TICK, &event, sizeof event);
}

bool verify_client_bench_run_started(verify_client_bench *bench, uint32_t run_id,
                                     const uint8_t playbook_hash[WORK_HASH_BYTES]) {
    work_run_started event = {0};
    if (bench == NULL || playbook_hash == NULL) return false;
    verify_client_bench_fill(event.job_id, WORK_JOB_ID_BYTES, 1u);
    verify_client_bench_fill(event.pub_id, WORK_PUB_ID_BYTES, 2u);
    memcpy(event.playbook_hash, playbook_hash, WORK_HASH_BYTES);
    verify_client_bench_fill(event.content_hash, WORK_HASH_BYTES, 3u);
    event.run_id = run_id;
    event.step_count = WORK_STEPS_MAX;
    event.site_id = 1u;
    return verify_client_bench_step(bench, WORK_RUN_STARTED, &event, sizeof event);
}

bool verify_client_bench_framecheck_done(verify_client_bench *bench, uint64_t request_num, uint8_t outcome) {
    framecheck_done event = {.request_num = request_num, .outcome = outcome};
    if (bench == NULL) return false;
    return verify_client_bench_step(bench, WORK_FRAMECHECK_DONE, &event, sizeof event);
}

bool verify_client_bench_screen_frame(verify_client_bench *bench, const uint8_t hash[WORK_HASH_BYTES], uint32_t byte_len) {
    work_guest_screen_frame event = {.frame_seq = 1u, .step_num = 0u, .byte_len = byte_len,
                                     .width = WORK_SCREEN_FRAME_WIDTH, .height = WORK_SCREEN_FRAME_HEIGHT};
    if (bench == NULL || hash == NULL) return false;
    memcpy(event.hash, hash, WORK_HASH_BYTES);
    return verify_client_bench_step(bench, WORK_GUEST_SCREEN_FRAME, &event, sizeof event);
}

bool verify_client_bench_landmark_frame(verify_client_bench *bench, const uint8_t hash[WORK_HASH_BYTES],
                                        uint32_t byte_len) {
    work_guest_screen_frame event = {.frame_seq = 1u, .step_num = (uint32_t)GUEST_SCREEN_LANDMARK_STEP,
                                     .byte_len = byte_len, .width = WORK_SCREEN_FRAME_WIDTH,
                                     .height = WORK_SCREEN_FRAME_HEIGHT};
    if (bench == NULL || hash == NULL) return false;
    memcpy(event.hash, hash, WORK_HASH_BYTES);
    return verify_client_bench_step(bench, WORK_GUEST_SCREEN_FRAME, &event, sizeof event);
}

const verify_client_state *verify_client_bench_state(const verify_client_bench *bench) {
    uint32_t bytes = 0u;
    const verify_client_state *ptr = evtest_state(&bench->kit.bench, "work.verify_client", &bytes);
    if (ptr == NULL || bytes != sizeof *ptr) return NULL;
    return ptr;
}

uint32_t verify_client_bench_output_count(const verify_client_bench *bench) {
    return evtest_output_count(&bench->kit.bench);
}

bool verify_client_bench_output(const verify_client_bench *bench, uint32_t index, ev_head *head,
                                const unsigned char **payload) {
    return evtest_output(&bench->kit.bench, index, head, payload);
}

uint32_t verify_client_bench_count_kind(const verify_client_bench *bench, uint16_t kind) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    uint32_t matches = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) break;
        if (head.kind == kind) matches += 1u;
    }
    return matches;
}

bool verify_client_bench_find_last(const verify_client_bench *bench, uint16_t kind, ev_head *head,
                                   const unsigned char **payload) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    for (uint32_t index = count; index > 0u; index--) {
        ev_head item;
        const unsigned char *ptr = NULL;
        if (!evtest_output(&bench->kit.bench, index - 1u, &item, &ptr)) return false;
        if (item.kind != kind) continue;
        if (head != NULL) *head = item;
        if (payload != NULL) *payload = ptr;
        return true;
    }
    return false;
}

bool verify_client_bench_outputs_contain(const verify_client_bench *bench, const void *needle, size_t needle_bytes) {
    uint32_t count = evtest_output_count(&bench->kit.bench);
    if (needle == NULL || needle_bytes == 0u) return false;
    for (uint32_t index = 0u; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench->kit.bench, index, &head, &payload)) break;
        if (payload == NULL || head.len < needle_bytes) continue;
        for (uint32_t offset = 0u; offset + needle_bytes <= head.len; offset++) {
            if (memcmp(payload + offset, needle, needle_bytes) == 0) return true;
        }
    }
    return false;
}
