#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench fuzz_bench;
static bool fuzz_opened;
static char fuzz_blob[DESK_ASK_TEXT_MAX];

static void desk_ask_fuzz_must(bool cond) {
    if (!cond) abort();
}

static uint32_t desk_ask_fuzz_tail_len(size_t size) {
    size_t raw = size > 6u ? size - 6u : 0u;
    return raw > 1024u ? 1024u : (uint32_t)raw;
}

static call_request desk_ask_fuzz_req(const uint8_t *data, size_t size, uint32_t tail_len) {
    uint16_t raw = size > 0u ? (uint16_t)(data[0] % 6u) : 0u;
    uint16_t tool = raw == 5u ? ASSIST_DESK_TOOL_BLOB : raw;
    uint8_t caller = size > 1u ? (uint8_t)(1u + (data[1] % 3u)) : 2u;
    uint32_t person = size > 2u && (data[2] & 1u) != 0u ? DESK_ASK_BENCH_WORKER : 99u;
    call_request req = {.ticket = {.conn = 1u, .person = person, .tool = tool, .caller = caller},
                        .address = {.system = 7u, .slot = ASSIST_SCOPE}, .args_bytes = tail_len};
    return req;
}

static void desk_ask_fuzz_seed_one(const uint8_t *data, size_t size) {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    desk_ask_bench_job_spec spec = {.num = 1u, .channel = 7u, .approved = 1u, .due_utc = 1800000050,
                                    .text = "Fuzz post text", .playbook_byte = 0xAAu};
    posting_content_event *item;
    desk_ask_content_result built;
    size_t copy = size > 6u ? size - 6u : 0u;
    if (size > 3u && (data[3] & 1u) != 0u) spec.image_count = 1u;
    desk_ask_fuzz_must(desk_ask_bench_seed_job(&spec, job_id, pub_id));
    if (copy > CALENDAR_TEXT_MAX) copy = CALENDAR_TEXT_MAX;
    item = &desk_ask_bench_content()->events[0];
    item->used = 1u;
    desk_ask_bench_id(item->event_id, 0x20u, 1u);
    item->has_name = copy > 0u ? 1u : 0u;
    item->name_len = (uint8_t)copy;
    if (copy > 0u) memcpy(item->name, data + 6u, copy);
    item->has_content = 1u;
    item->djs_bytes = (uint16_t)(copy <= CALENDAR_DJS_MAX ? copy : CALENDAR_DJS_MAX);
    if (item->djs_bytes > 0u) memcpy(item->djs, data + 6u, item->djs_bytes);
    built = desk_ask_build_content_json(desk_ask_bench_content(), pub_id, fuzz_blob, sizeof fuzz_blob);
    desk_ask_fuzz_must(built.bytes <= DESK_ASK_TEXT_MAX);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t tail_len = desk_ask_fuzz_tail_len(size);
    call_request req = desk_ask_fuzz_req(data, size, tail_len);
    const unsigned char *tail = size > 6u ? data + 6u : (const unsigned char *)"";
    int64_t now_utc = size > 4u && data[4] == 0u ? 0 : DESK_ASK_BENCH_START_UTC;
    if (!fuzz_opened) {
        desk_ask_fuzz_must(desk_ask_bench_open(&fuzz_bench));
        fuzz_opened = true;
    }
    desk_ask_bench_reset_facts(&fuzz_bench);
    desk_ask_fuzz_must(desk_ask_bench_set_caller(&fuzz_bench, DESK_ASK_BENCH_WORKER, 1u) == EVTEST_OK);
    if (size > 5u && (data[5] & 1u) != 0u) desk_ask_fuzz_seed_one(data, size);
    (void)desk_ask_bench_ask_raw(&fuzz_bench, &req, (core_str_t){.ptr = (const char *)tail, .len = tail_len},
                                 now_utc);
    desk_ask_fuzz_must(desk_ask_bench_records_valid(&fuzz_bench));
    desk_ask_fuzz_must(desk_ask_caller_count(desk_ask_bench_state()) <= DESK_ASK_CALLERS_CAP);
    desk_ask_fuzz_must(desk_ask_active_lease_count(desk_ask_bench_state()) <= DESK_ASK_LEASES_CAP);
    if (size > 5u && (data[5] & 2u) != 0u) {
        (void)desk_ask_bench_tick(&fuzz_bench, DESK_ASK_BENCH_START_UTC + 1000);
        desk_ask_fuzz_must(desk_ask_bench_records_valid(&fuzz_bench));
    }
    return 0;
}
