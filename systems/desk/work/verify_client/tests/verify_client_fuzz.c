#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/verify_client/tests/verify_client_bench.h"
#include "systems/desk/work/verify_client/verify_client.h"

enum { VERIFY_CLIENT_FUZZ_BODY_MAX = 512 };

static verify_client_bench verify_client_fuzz_bench;
static uint8_t verify_client_fuzz_frame_hash[WORK_HASH_BYTES];
static uint8_t verify_client_fuzz_field_hash[WORK_HASH_BYTES];
static unsigned char verify_client_fuzz_frame[] = {0x89u, 0x50u, 0x4Eu, 0x47u, 0x44u, 0x55u};
static char verify_client_fuzz_field[] = "Field";
static char verify_client_fuzz_body[VERIFY_CLIENT_FUZZ_BODY_MAX];

static uint8_t verify_client_fuzz_qid(uint8_t selector) {
    static const uint8_t choices[6] = {WORK_QID_SESSION_ALIVE, WORK_QID_NO_BLOCKER, WORK_QID_SCREEN_MATCHES,
                                       WORK_QID_PREVIEW_MATCHES, WORK_QID_SUBMIT_READY, WORK_QID_READBACK_OUTCOME};
    return choices[selector % 6u];
}

static void verify_client_fuzz_check_outputs(uint32_t replies, uint32_t usages) {
    uint32_t count = verify_client_bench_output_count(&verify_client_fuzz_bench);
    for (uint32_t index = 0u; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!verify_client_bench_output(&verify_client_fuzz_bench, index, &head, &payload)) abort();
        if (head.kind == WORK_VERIFY_REPLIED) {
            const work_verify_replied *event = (const work_verify_replied *)payload;
            if (event->answer_code < WORK_VERIFY_YES || event->answer_code > WORK_VERIFY_MAX) abort();
            replies += 1u;
        } else if (head.kind == WORK_VERIFY_USAGE) {
            const work_verify_usage *event = (const work_verify_usage *)payload;
            if (event->answer_code < WORK_VERIFY_YES || event->answer_code > WORK_VERIFY_MAX) abort();
            usages += 1u;
        }
    }
    if (replies != usages) abort();
}

static void verify_client_fuzz_ask(const uint8_t *data, size_t size) {
    uint8_t qid = verify_client_fuzz_qid(data[0]);
    verify_client_bench_ask_spec spec = {.run_id = 1u, .step_index = 0u, .question_code = qid,
        .field_code = WORK_FIELD_TITLE, .preview = qid == WORK_QID_PREVIEW_MATCHES ? 1u : 0u};
    memcpy(spec.frame_hash, verify_client_fuzz_frame_hash, WORK_HASH_BYTES);
    memcpy(spec.field_hash, verify_client_fuzz_field_hash, WORK_HASH_BYTES);
    if (spec.preview != 0u) {
        if (!verify_client_bench_preview(&verify_client_fuzz_bench, &spec)) abort();
    } else if (!verify_client_bench_ask(&verify_client_fuzz_bench, &spec)) abort();
    if ((data[1] & 1u) != 0u) {
        if (!verify_client_bench_tick(&verify_client_fuzz_bench, data[1] & 3u)) abort();
    }
    (void)size;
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
        .body_len = body_len, .status = 200u, .outcome = data[1] % 12u, .exchanged = 1u,
        .in_blob = (data[1] & 2u) != 0u ? 1u : 0u};
    if (!verify_client_bench_answered(&verify_client_fuzz_bench, &spec)) abort();
    verify_client_fuzz_check_outputs(0u, 0u);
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
