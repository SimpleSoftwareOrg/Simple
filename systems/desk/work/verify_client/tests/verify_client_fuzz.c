#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "systems/desk/work/verify_client/tests/verify_client_bench.h"
#include "systems/desk/work/verify_client/verify_client.h"

enum { VERIFY_CLIENT_FUZZ_BODY_MAX = 512 };

static verify_client_bench verify_client_fuzz_bench;
static uint8_t verify_client_fuzz_frame_hash[WORK_HASH_BYTES];
static uint8_t verify_client_fuzz_field_hash[WORK_HASH_BYTES];
static uint8_t verify_client_fuzz_playbook_hash[WORK_HASH_BYTES];
static unsigned char verify_client_fuzz_frame[] = {0x89u, 0x50u, 0x4Eu, 0x47u, 0x44u, 0x55u};
static char verify_client_fuzz_field[] = "Field";
static char verify_client_fuzz_body[VERIFY_CLIENT_FUZZ_BODY_MAX];
static work_screen_check verify_client_fuzz_records[4];
static work_control_check verify_client_fuzz_controls[4];

static uint8_t verify_client_fuzz_byte(const uint8_t *data, size_t size, size_t index) {
    if (size == 0u) return 0u;
    return data[index % size];
}

static uint8_t verify_client_fuzz_qid(uint8_t selector) {
    static const uint8_t choices[8] = {WORK_QID_NONE, WORK_QID_SESSION_ALIVE, WORK_QID_NO_BLOCKER,
                                       WORK_QID_SCREEN_MATCHES, WORK_QID_LOCATE_CONTROL,
                                       WORK_QID_PREVIEW_MATCHES, WORK_QID_SUBMIT_READY,
                                       WORK_QID_READBACK_OUTCOME};
    return choices[selector % 8u];
}

static void verify_client_fuzz_check_reply(const unsigned char *payload, uint32_t *replies) {
    work_verify_replied event;
    memcpy(&event, payload, sizeof event);
    if (event.answer_code < WORK_VERIFY_YES || event.answer_code > WORK_VERIFY_MAX) abort();
    *replies += 1u;
}

static void verify_client_fuzz_check_usage(const unsigned char *payload, uint32_t *usages) {
    work_verify_usage event;
    memcpy(&event, payload, sizeof event);
    if (event.answer_code < WORK_VERIFY_YES || event.answer_code > WORK_VERIFY_MAX) abort();
    *usages += 1u;
}

static void verify_client_fuzz_check_wanted(const unsigned char *payload) {
    framecheck_wanted wanted;
    memcpy(&wanted, payload, sizeof wanted);
    if (wanted.request_num == 0u || wanted.kind < FRAMECHECK_KIND_HASH ||
        wanted.kind > FRAMECHECK_KIND_CROP || wanted.tol_pct > FRAMECHECK_TOL_MAX) abort();
}

static void verify_client_fuzz_check_outputs(void) {
    uint32_t count = verify_client_bench_output_count(&verify_client_fuzz_bench);
    uint32_t replies = 0u;
    uint32_t usages = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!verify_client_bench_output(&verify_client_fuzz_bench, index, &head, &payload)) abort();
        if (head.kind == WORK_VERIFY_REPLIED) verify_client_fuzz_check_reply(payload, &replies);
        else if (head.kind == WORK_VERIFY_USAGE) verify_client_fuzz_check_usage(payload, &usages);
        else if (head.kind == WORK_FRAMECHECK_WANTED) verify_client_fuzz_check_wanted(payload);
    }
    if (usages > replies) abort();
}

static void verify_client_fuzz_build_records(const uint8_t *data, size_t size, uint16_t *out_count) {
    uint16_t count = (uint16_t)(1u + verify_client_fuzz_byte(data, size, 0u) % 4u);
    for (uint16_t index = 0u; index < count; index++) {
        work_screen_check *record = &verify_client_fuzz_records[index];
        uint8_t kind_byte = (uint8_t)(index % 2u == 0u ? WORK_SCREEN_KIND_HASH : WORK_SCREEN_KIND_CROP);
        memset(record, 0, sizeof *record);
        record->step_index = (uint16_t)(index / 2u);
        record->kind = kind_byte;
        if (kind_byte == WORK_SCREEN_KIND_CROP) {
            record->tol_pct = (uint8_t)(verify_client_fuzz_byte(data, size, 4u + index) % 101u);
            record->delta = verify_client_fuzz_byte(data, size, 8u + index);
        }
        record->left = (uint16_t)(verify_client_fuzz_byte(data, size, 2u + index) % 8u);
        record->top = (uint16_t)(verify_client_fuzz_byte(data, size, 3u + index) % 8u);
        record->width = (uint16_t)(1u + verify_client_fuzz_byte(data, size, 6u + index) % 64u);
        record->height = (uint16_t)(1u + verify_client_fuzz_byte(data, size, 7u + index) % 64u);
        verify_client_bench_fill(record->ref_hash, WORK_HASH_BYTES, verify_client_fuzz_byte(data, size, 10u + index));
    }
    *out_count = count;
}

static void verify_client_fuzz_landmark_setup(const uint8_t *data, size_t size) {
    work_step step;
    uint8_t selector = verify_client_fuzz_byte(data, size, 3u);
    memset(&step, 0, sizeof step);
    step.kind = WORK_STEP_WAIT;
    step.cap_ticks = 10u;
    if ((selector & 1u) != 0u) step.flags = WORK_STEP_FLAG_LANDMARK;
    else step.question_code = WORK_QID_SESSION_ALIVE;
    if (!verify_client_bench_playbook_loaded(&verify_client_fuzz_bench, verify_client_fuzz_playbook_hash,
                                             &step, 1u)) abort();
    if (!verify_client_bench_landmark_wanted(&verify_client_fuzz_bench, 1u + selector, 1u,
                                             verify_client_fuzz_playbook_hash)) abort();
}

static void verify_client_fuzz_build_controls(const uint8_t *data, size_t size, uint16_t *out_count) {
    uint16_t count = (uint16_t)(1u + verify_client_fuzz_byte(data, size, 0u) % 4u);
    for (uint16_t index = 0u; index < count; index++) {
        work_control_check *record = &verify_client_fuzz_controls[index];
        uint8_t selector = verify_client_fuzz_byte(data, size, 12u + index);
        memset(record, 0, sizeof *record);
        record->step_index = index;
        record->left = (uint16_t)(verify_client_fuzz_byte(data, size, 2u + index) % 8u);
        record->top = (uint16_t)(verify_client_fuzz_byte(data, size, 3u + index) % 8u);
        record->width = (uint16_t)(1u + verify_client_fuzz_byte(data, size, 6u + index) % 64u);
        record->height = (uint16_t)(1u + verify_client_fuzz_byte(data, size, 7u + index) % 64u);
        record->has_crop = (selector & 1u) != 0u ? 1u : 0u;
        if ((selector & 2u) != 0u || record->has_crop == 0u) record->fallback_qid = WORK_QID_LOCATE_CONTROL;
        if (record->has_crop != 0u) {
            record->tol_pct = (uint8_t)(verify_client_fuzz_byte(data, size, 4u + index) % 101u);
            record->delta = verify_client_fuzz_byte(data, size, 8u + index);
            verify_client_bench_fill(record->crop_hash, WORK_HASH_BYTES,
                                     verify_client_fuzz_byte(data, size, 9u + index));
        }
        if (record->fallback_qid == WORK_QID_LOCATE_CONTROL) {
            record->label_len = (uint8_t)(1u + verify_client_fuzz_byte(data, size, 10u + index) % 64u);
            for (uint8_t label_index = 0u; label_index < record->label_len; label_index++) {
                record->label[label_index] =
                    (uint8_t)(0x20u + verify_client_fuzz_byte(data, size, 14u + index + label_index) % 0x5Eu);
            }
        }
    }
    *out_count = count;
}

static void verify_client_fuzz_prepare(const uint8_t *data, size_t size, uint32_t *out_run_id) {
    uint16_t count = 0u;
    uint32_t run_id = 1u + verify_client_fuzz_byte(data, size, 1u) % 5u;
    verify_client_bench_fill(verify_client_fuzz_playbook_hash, WORK_HASH_BYTES,
                             verify_client_fuzz_byte(data, size, 0u));
    verify_client_fuzz_build_records(data, size, &count);
    if (!verify_client_bench_screen_checks(&verify_client_fuzz_bench, verify_client_fuzz_playbook_hash,
                                           verify_client_fuzz_records, count)) abort();
    verify_client_fuzz_build_controls(data, size, &count);
    if (!verify_client_bench_control_checks(&verify_client_fuzz_bench, verify_client_fuzz_playbook_hash,
                                            verify_client_fuzz_controls, count)) abort();
    if (!verify_client_bench_run_started(&verify_client_fuzz_bench, run_id, verify_client_fuzz_playbook_hash)) abort();
    if (!verify_client_bench_screen_frame(&verify_client_fuzz_bench, verify_client_fuzz_frame_hash,
                                          (uint32_t)sizeof verify_client_fuzz_frame)) abort();
    verify_client_fuzz_landmark_setup(data, size);
    if ((verify_client_fuzz_byte(data, size, 6u) & 4u) != 0u) run_id = WORK_LANDMARK_RUN_ID;
    *out_run_id = run_id;
}

static void verify_client_fuzz_extra_lock(uint8_t selector) {
    if ((selector & 1u) != 0u) {
        if (!verify_client_bench_console_locked(&verify_client_fuzz_bench)) abort();
    }
    if ((selector & 2u) != 0u) {
        if (!verify_client_bench_console_unlocked(&verify_client_fuzz_bench)) abort();
    }
    if ((selector & 4u) != 0u) {
        if (!verify_client_bench_screen_refused(&verify_client_fuzz_bench)) abort();
    }
}

static void verify_client_fuzz_extra_timeout(uint8_t selector, const uint8_t *data, size_t size) {
    if ((selector & 8u) != 0u) {
        if (!verify_client_bench_landmark_frame(&verify_client_fuzz_bench, verify_client_fuzz_frame_hash,
                                                (uint32_t)sizeof verify_client_fuzz_frame)) abort();
    }
    if ((selector & 16u) != 0u) {
        if (!verify_client_bench_work_tick(&verify_client_fuzz_bench, verify_client_fuzz_byte(data, size, 8u))) abort();
    }
    if ((selector & 32u) != 0u) {
        if (!verify_client_bench_landmark_replied(&verify_client_fuzz_bench, verify_client_fuzz_frame_hash,
                                                  0u, WORK_VERIFY_NO)) abort();
    }
}

static void verify_client_fuzz_extra_inputs(const uint8_t *data, size_t size) {
    uint8_t selector = verify_client_fuzz_byte(data, size, 7u);
    verify_client_fuzz_extra_lock(selector);
    verify_client_fuzz_extra_timeout(selector, data, size);
}

static void verify_client_fuzz_ask(const uint8_t *data, size_t size) {
    uint8_t qid = verify_client_fuzz_qid(verify_client_fuzz_byte(data, size, 0u));
    uint32_t run_id = 0u;
    verify_client_bench_ask_spec spec = {0};
    verify_client_fuzz_prepare(data, size, &run_id);
    spec.run_id = run_id;
    spec.step_index = (uint16_t)(verify_client_fuzz_byte(data, size, 3u) % 3u);
    spec.question_code = qid;
    spec.field_code = WORK_FIELD_TITLE;
    spec.preview = qid == WORK_QID_PREVIEW_MATCHES ? 1u : 0u;
    memcpy(spec.frame_hash, verify_client_fuzz_frame_hash, WORK_HASH_BYTES);
    memcpy(spec.field_hash, verify_client_fuzz_field_hash, WORK_HASH_BYTES);
    if (spec.preview != 0u) {
        if (!verify_client_bench_preview(&verify_client_fuzz_bench, &spec)) abort();
    } else if (!verify_client_bench_ask(&verify_client_fuzz_bench, &spec)) abort();
    if ((verify_client_fuzz_byte(data, size, 1u) & 1u) != 0u) {
        if (!verify_client_bench_framecheck_done(&verify_client_fuzz_bench, 1u,
                (uint8_t)(FRAMECHECK_MATCH + verify_client_fuzz_byte(data, size, 2u) % 7u))) abort();
        if (!verify_client_bench_framecheck_done(&verify_client_fuzz_bench, 2u,
                (uint8_t)(FRAMECHECK_MATCH + verify_client_fuzz_byte(data, size, 3u) % 7u))) abort();
    }
    if ((verify_client_fuzz_byte(data, size, 4u) & 1u) != 0u) {
        if (!verify_client_bench_tick(&verify_client_fuzz_bench, verify_client_fuzz_byte(data, size, 5u) & 3u)) abort();
    }
    verify_client_fuzz_extra_inputs(data, size);
}

static void verify_client_fuzz_setup(void) {
    if (!verify_client_bench_open(&verify_client_fuzz_bench, verify_client_bench_scripted_codec())) abort();
    verify_client_bench_add_blob(&verify_client_fuzz_bench, verify_client_fuzz_frame,
                                 sizeof verify_client_fuzz_frame, verify_client_fuzz_frame_hash);
    verify_client_bench_add_blob(&verify_client_fuzz_bench, verify_client_fuzz_field,
                                 (uint32_t)strlen(verify_client_fuzz_field), verify_client_fuzz_field_hash);
}

static void verify_client_fuzz_answer(const uint8_t *data, size_t size) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request_blobs fixed;
    uint32_t body_len;
    if (!verify_client_bench_find_last(&verify_client_fuzz_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload)) {
        return;
    }
    memcpy(&fixed, payload, sizeof fixed);
    body_len = (uint32_t)(size - 2u);
    if (body_len > VERIFY_CLIENT_FUZZ_BODY_MAX) body_len = VERIFY_CLIENT_FUZZ_BODY_MAX;
    if (body_len > 0u) memcpy(verify_client_fuzz_body, data + 2u, body_len);
    verify_client_bench_answer_spec spec = {.go_seq = fixed.go_seq, .body = verify_client_fuzz_body,
        .body_len = body_len, .status = 200u, .outcome = (uint8_t)(verify_client_fuzz_byte(data, size, 1u) % 12u),
        .exchanged = 1u, .in_blob = (verify_client_fuzz_byte(data, size, 1u) & 2u) != 0u ? 1u : 0u};
    if (!verify_client_bench_answered(&verify_client_fuzz_bench, &spec)) abort();
    verify_client_fuzz_check_outputs();
    if (evtest_kit_spoiled(&verify_client_fuzz_bench.kit)) abort();
    if (evtest_kit_refusal(&verify_client_fuzz_bench.kit).reason != EV_REFUSED_NONE) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2u) return 0;
    verify_client_fuzz_setup();
    verify_client_fuzz_ask(data, size);
    verify_client_fuzz_answer(data, size);
    return 0;
}
