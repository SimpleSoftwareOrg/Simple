#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz_call.h"

enum { STATUSES = 16, NOWS = 8, SPANS = 8, RETRIES = 6, TURNS_MOST = 20, HASH_FILL = 0x5A, PLAIN_MOST = 12, POOL = 6 };

static const uint16_t statuses[STATUSES] = {200, 200, 200, 200, 204, 429, 401, 403, 400, 500, 0, 599, 600, 65535, 199, 201};
static const int64_t nows[NOWS] = {1717000000, 1735600000, 1711846800, 0, -5, 604800, 604801, 4102444800};
static const int64_t spans[SPANS] = {1800, 1, 259200, 259201, 0, -1, 86400, 3600};
static const uint32_t retries[RETRIES] = {0, 3599, 3600, 3601, 30, UINT32_MAX};
static const uint32_t terminal_pool[POOL] = {7, 1001, 4294967295u, 0, 5, 9};
static viva_fuzz_call call;
static viva_fuzz_record actual[VIVA_FUZZ_EXPECTED_MAX];
static uint32_t actual_count;
static _Alignas(8) unsigned char answer_room[OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX];

static void take_outputs(void) {
    for (uint32_t index = 0; index < host_outputs(); index++) {
        const fuzz_output *made = host_output_at(index);
        viva_parse_fuzz_require(actual_count < VIVA_FUZZ_EXPECTED_MAX);
        viva_fuzz_record_set(&actual[actual_count], made->head.kind, made->payload, made->head.len);
        actual_count++;
    }
}

static int32_t start_day_of(uint8_t pick, uint8_t spread) {
    static const int32_t edges[4] = {BANK_DAY_MIN - 1, BANK_DAY_MIN, BANK_DAY_MAX, BANK_DAY_MAX + 1};
    if ((pick & 0x30u) == 0x30u) return edges[spread % 4u];
    return 19700 + spread * 3;
}

static void setup_config(viva_fuzz_bytes *bytes) {
    viva_parse_config *config = &call.config;
    uint8_t pick = viva_fuzz_byte(bytes), spread = viva_fuzz_byte(bytes);
    static const uint8_t counts[8] = {0, 1, 2, 3, 16, 17, 255, 0};
    config->start_set = (pick & 1u) != 0 ? 0u : 1u;
    config->start_day = start_day_of(pick, spread);
    config->terminal_count = counts[(pick >> 1) & 7u];
    for (uint32_t place = 0; place < VIVA_PARSE_TERMINALS_MAX; place++) {
        config->terminals[place] = terminal_pool[(spread + place * (pick >> 6)) % POOL];
    }
    if (config->terminal_count == 17u) config->terminals[VIVA_PARSE_TERMINALS_MAX - 1u] = 4242;
}

static void setup_arg(viva_fuzz_bytes *bytes) {
    viva_arg *arg = &call.arg;
    uint8_t pick = viva_fuzz_mode(bytes), shape = viva_fuzz_byte(bytes);
    arg->now_utc = nows[pick < VIVA_FUZZ_WILD ? pick % 3u : pick % NOWS] + viva_fuzz_byte(bytes);
    if ((shape & 3u) != 0) {
        arg->from_utc = arg->now_utc - 86400 * (int64_t)(shape >> 2) - 7;
        arg->to_utc = arg->from_utc + spans[(shape >> 5) % SPANS];
    }
    if ((shape & 3u) == 2u) arg->from_utc = -arg->from_utc;
    if ((shape & 3u) == 3u) arg->to_utc = 0;
    arg->mark_utc = (pick & 8u) != 0 ? arg->now_utc - 600 : (int64_t)(pick & 4u) - 2;
    arg->flags = (pick & 0x10u) != 0 ? VIVA_ARG_LAST_WINDOW : 0u;
    arg->flags |= (pick & 0x20u) != 0 ? VIVA_ARG_FIRST_WINDOW : 0u;
    arg->page = pick >= VIVA_FUZZ_WILD && (pick & 0x40u) != 0 ? 0u : 1u + (pick & 1u);
    arg->wallet = viva_fuzz_u32(bytes);
}

static void setup_token(viva_fuzz_bytes *bytes, outcall_answered *answered) {
    uint8_t pick = viva_fuzz_mode(bytes);
    static const uint64_t lives[6] = {299, 300, 3600, 86400, 86401, 0};
    answered->captured = pick < VIVA_FUZZ_WILD || (pick & 1u) != 0 ? 1u : 0u;
    answered->plain_count = pick < VIVA_FUZZ_WILD || (pick & 2u) != 0 ? 1u + (pick & 1u) : 0u;
    answered->plain_state[0] = pick < VIVA_FUZZ_WILD || (pick & 4u) != 0 ? 1u : (uint8_t)((pick >> 3) % 3u);
    answered->plain_number[0] = lives[pick < VIVA_FUZZ_WILD ? 1u + (pick % 3u) : (pick >> 4) % 6u];
}

static void setup_answered(viva_fuzz_bytes *bytes) {
    outcall_answered *answered = &call.answered;
    uint8_t pick = viva_fuzz_mode(bytes), more = viva_fuzz_byte(bytes);
    memset(answered, 0, sizeof *answered);
    answered->go_seq = 1;
    answered->status = statuses[pick < VIVA_FUZZ_WILD ? 0u : pick % STATUSES];
    answered->outcome = (more & 0xF0u) == 0xF0u ? (uint8_t)(1u + more % 11u) : 0u;
    answered->exchanged = (more & 0x0Cu) == 0x0Cu ? (uint8_t)(more & 3u) : 1u;
    answered->retry_after_s = retries[(more >> 4) % RETRIES];
    memset(answered->blob_hash, HASH_FILL, sizeof answered->blob_hash);
    answered->blob_hash[0] = viva_fuzz_byte(bytes);
    call.driver = answered->outcome;
    call.blob = (pick & 0x20u) != 0;
    call.blob_missing = pick >= VIVA_FUZZ_WILD && (more & 0x0Cu) == 0x08u;
    if (call.operation == VIVA_OP_TOKEN) setup_token(bytes, answered);
}

static uint32_t answer_bytes(uint8_t plain) {
    core_str_t body = viva_fuzz_doc_body();
    outcall_answered *answered = &call.answered;
    uint32_t extra = call.blob ? 0u : plain % PLAIN_MOST;
    answered->in_blob = call.blob ? 1u : 0u;
    answered->body_bytes = call.blob ? 0u : (uint32_t)body.len;
    answered->plain_bytes_1 = (uint16_t)extra;
    memcpy(answer_room, answered, sizeof *answered);
    if (!call.blob) memcpy(answer_room + sizeof *answered, body.ptr, body.len);
    memset(answer_room + sizeof *answered + answered->body_bytes, '#', extra);
    return answered->body_bytes + extra;
}

static void start_host(void) {
    outcall_go sent;
    unsigned char hash[VIVA_HASH_BYTES];
    memset(&sent, 0, sizeof sent);
    sent.call = BENCH_CALL;
    sent.operation = call.operation;
    memcpy(sent.arg, &call.arg, sizeof sent.arg);
    memcpy(hash, call.answered.blob_hash, sizeof hash);
    if (call.blob_missing) hash[1] ^= 1u;
    host_reset();
    *host_config() = call.config;
    host_set_blob(hash, viva_fuzz_doc_body());
    host_fold(VIVA_OUTCALL_GO, &sent, sizeof sent);
    host_refuse_at(call.refuse_at);
    actual_count = 0;
}

static void drive(uint32_t tail) {
    clock_tick tick;
    uint32_t length = (uint32_t)sizeof call.answered + tail;
    memset(&tick, 0, sizeof tick);
    host_deliver(VIVA_OUTCALL_ANSWERED, answer_room, length, tail);
    take_outputs();
    for (uint32_t turn = 0; turn < TURNS_MOST && host_walk()->walking != 0 && !host_refused(); turn++) {
        host_deliver(VIVA_CLOCK_TICK, (const unsigned char *)&tick, sizeof tick, 0);
        take_outputs();
        if (host_refused() || host_outputs() == 0) break;
        host_follow(0);
        take_outputs();
    }
    if (host_refused()) return;
    host_deliver(VIVA_OUTCALL_ANSWERED, answer_room, length, tail);
    viva_parse_fuzz_require(host_outputs() == 0);
    host_deliver(VIVA_CLOCK_TICK, (const unsigned char *)&tick, sizeof tick, 0);
    viva_parse_fuzz_require(host_outputs() == 0);
}

static void dump(void) {
    const char *path = getenv("VIVA_FUZZ_DUMP");
    core_str_t body = viva_fuzz_doc_body();
    FILE *file = path == NULL ? NULL : fopen(path, "wb");
    if (file == NULL) return;
    fwrite(body.ptr, 1, body.len, file);
    fclose(file);
    for (uint32_t index = 0; index < actual_count; index++) {
        const outcall_result *result = (const outcall_result *)(const void *)actual[index].payload;
        if (actual[index].kind == VIVA_OUTCALL_RESULT) fprintf(stderr, "result outcome %u answer %u\n", result->outcome, result->done_arg[40]);
    }
    fprintf(stderr, "blob %d missing %d status %u driver %u elements %u refuse %u\n", call.blob, call.blob_missing,
            call.answered.status, call.driver, call.elements, call.refuse_at);
}

static void report(uint32_t index) {
    dump();
    const viva_fuzz_record *want = &call.expect.records[index];
    const viva_fuzz_record *got = &actual[index];
    fprintf(stderr, "op %u record %u of %u/%u: kind %u/%u len %u/%u\n", call.operation, index, call.expect.count,
            actual_count, want->kind, got->kind, want->len, got->len);
    for (uint32_t place = 0; place < want->len && place < got->len; place++) {
        if (want->payload[place] != got->payload[place]) fprintf(stderr, " byte %u: %02x/%02x\n", place, want->payload[place], got->payload[place]);
    }
}

static void compare(void) {
    uint32_t count = call.expect.count;
    if (call.refuse_at > 0 && call.refuse_at <= count) count = call.refuse_at - 1u;
    for (uint32_t index = 0; index < count && index < actual_count; index++) {
        const viva_fuzz_record *want = &call.expect.records[index];
        bool same = want->kind == actual[index].kind && want->len == actual[index].len &&
                    memcmp(want->payload, actual[index].payload, want->len) == 0;
        if (!same) report(index);
        viva_parse_fuzz_require(same);
    }
    if (actual_count != count) dump();
    if (actual_count != count) fprintf(stderr, "op %u: %u records, expected %u\n", call.operation, actual_count, count);
    viva_parse_fuzz_require(actual_count == count);
}

void viva_fuzz_call_case(const uint8_t *data, size_t size) {
    viva_fuzz_bytes bytes = {.data = data, .size = size, .offset = 0, .salt = 0, .spill = 2166136261u, .tame = false};
    for (size_t place = 0; place < size; place++) bytes.spill = (bytes.spill ^ data[place]) * 16777619u;
    bytes.spill |= 1u;
    uint8_t pick = viva_fuzz_byte(&bytes), refuse = viva_fuzz_byte(&bytes), plain = viva_fuzz_byte(&bytes);
    memset(&call.envelope, 0, sizeof call.envelope);
    memset(&call.config, 0, sizeof call.config);
    memset(&call.arg, 0, sizeof call.arg);
    call.elements = 0;
    call.first_offset = 0;
    call.operation = (uint16_t)(1u + pick % 5u);
    call.refuse_at = (refuse & 0xE0u) == 0xE0u ? 1u + (refuse & 0x1Fu) * ((refuse & 0x10u) != 0 ? 9u : 1u) : 0u;
    setup_config(&bytes);
    setup_arg(&bytes);
    setup_answered(&bytes);
    viva_fuzz_body(&bytes, &call);
    if (viva_fuzz_doc_used() + PLAIN_MOST > OUTCALL_ANSWERED_TAIL_MAX) call.blob = true;
    if (!call.blob) call.blob_missing = false;
    viva_fuzz_expect_call(&call);
    start_host();
    drive(answer_bytes(plain));
    compare();
}
