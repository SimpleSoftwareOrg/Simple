#include "systems/posting/channels/notice_send/tests/notice_send_bench.h"

#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_values/posting_values.h"

enum { SEND_BENCH_SLOTS = 2, SEND_BENCH_AREA = 262144, SEND_BENCH_ROOM = 32768 };

static notice_send_state send_state;
static _Alignas(16) unsigned char send_area[SEND_BENCH_AREA];
static _Alignas(16) unsigned char send_journal[SEND_BENCH_JOURNAL];
static _Alignas(16) notice_send_scratch send_scratch;
static _Alignas(16) unsigned char send_room[SEND_BENCH_ROOM];

static const ev_entry *const send_foreign_entries[SEND_BENCH_SLOTS] = {&editorial_notices_set_entry, &editorial_notice_wanted_entry};
static const ev_catalog send_foreign = {.name = "posting.foreign", .scope = EV_SCOPE_FOREIGN,
                                        .entries = send_foreign_entries, .entry_count = SEND_BENCH_SLOTS};
static const ev_bind send_binds[SEND_BENCH_SLOTS] = {{0, SEND_BENCH_FOREIGN + 0}, {1, SEND_BENCH_FOREIGN + 1}};
static const ev_instance send_instances[] = {{.module = &notice_send_module, .state = &send_state, .state_bytes = sizeof send_state,
                                              .binds = send_binds, .bind_count = SEND_BENCH_SLOTS}};
static const ev_subsystem send_subsystem = {.name = "channels", .catalog = &channels_catalog, .instances = send_instances,
                                            .instance_count = 1};
static const ev_kind_ref send_inputs[] = {{CHANNELS_OUTCALL_GO, &outcall_go_entry}, {CHANNELS_OUTCALL_ANSWERED, &outcall_answered_entry},
                                          {CHANNELS_OUTCALL_DONE, &outcall_done_entry}, {CHANNELS_CLOCK_TICK, &clock_tick_entry}};

void send_bench_open(notice_send_bench *bench) {
    evwire_report report;
    evtest_config cfg = {.system_name = "posting", .subsystem = &send_subsystem, .foreign = &send_foreign,
                         .module = "channels.notice_send", .area = send_area, .area_bytes = sizeof send_area,
                         .scratch = &send_scratch, .scratch_bytes = sizeof send_scratch, .system_number = 1u};
    evtest_kit_config extra = {.journal = send_journal, .journal_bytes = sizeof send_journal, .step_bytes = SEND_BENCH_STEP,
                               .inputs = send_inputs, .input_count = 4};
    memset(bench, 0, sizeof *bench);
    memset(&send_state, 0, sizeof send_state);
    if (evtest_kit_open(&bench->kit, &cfg, &extra, &report) != EVTEST_OK) abort();
}

void send_bench_restart(notice_send_bench *bench) {
    if (evtest_kit_refold(&bench->kit) != EVTEST_OK) abort();
}

static uint32_t send_u32(size_t value) {
    uint32_t small = 0u;
    if (!posting_values_narrow_u32(value, &small)) abort();
    return small;
}

static void send_take_request(notice_send_bench *bench, const ev_head *head, const unsigned char *payload) {
    uint32_t bytes = head->len - OUTCALL_REQUEST_BYTES;
    if (head->len < OUTCALL_REQUEST_BYTES || bytes >= sizeof bench->request) abort();
    memset(bench->request, 0, sizeof bench->request);
    memcpy(&bench->fixed, payload, sizeof bench->fixed);
    memcpy(bench->request, payload + sizeof bench->fixed, bytes);
    bench->requests += 1u;
}

static void send_take_one(notice_send_bench *bench, const ev_head *head, const unsigned char *payload) {
    if (head->kind == CHANNELS_CLOCK_WAKE) bench->wakes += 1u;
    if (head->kind == CHANNELS_OUTCALL_REQUEST) send_take_request(bench, head, payload);
    if (head->kind == CHANNELS_OUTCALL_WANT) {
        memcpy(&bench->want, payload, sizeof bench->want);
        bench->wants += 1u;
    }
    if (head->kind == CHANNELS_OUTCALL_RESULT) {
        memcpy(&bench->result, payload, sizeof bench->result);
        bench->results += 1u;
    }
    if (head->kind == CHANNELS_NOTICE_ENDED) {
        memcpy(&bench->ended, payload, sizeof bench->ended);
        bench->ends += 1u;
    }
}

static void send_take(notice_send_bench *bench) {
    for (uint32_t index = 0; index < evtest_output_count(&bench->kit.bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (evtest_output(&bench->kit.bench, index, &head, &payload)) send_take_one(bench, &head, payload);
    }
}

static void send_step(notice_send_bench *bench, const evtest_event *event) {
    if (evtest_kit_step(&bench->kit, event) != EVTEST_OK) abort();
    send_take(bench);
    if (evtest_kit_fold_outputs(&bench->kit) != EVTEST_OK) abort();
}

static void send_hear(notice_send_bench *bench, const evtest_event *event) {
    if (evtest_kit_deliver(&bench->kit, event) != EVTEST_OK) abort();
    send_take(bench);
    if (evtest_kit_fold_delivery(&bench->kit, event) != EVTEST_OK) abort();
}

void send_bench_set(notice_send_bench *bench, int64_t chat_id, uint8_t enabled) {
    const editorial_notices_set set = {.chat_id = chat_id, .person = 1u, .daily_min = 600u, .enabled = enabled};
    const evtest_event event = {.kind = SEND_BENCH_FOREIGN + 0, .len = sizeof set, .payload = &set,
                                .time_us = SEND_BENCH_NOON * INT64_C(1000000)};
    if (evtest_kit_fold(&bench->kit, &event) != EVTEST_OK) abort();
}

void send_bench_write(notice_send_bench *bench, uint32_t number, const char *text) {
    editorial_notice_wanted wanted = {.number = number, .alerts = 1u, .is_first = bench->is_first};
    size_t bytes = strlen(text);
    evtest_event event = {.kind = SEND_BENCH_FOREIGN + 1, .payload = send_room, .time_us = SEND_BENCH_NOON * INT64_C(1000000)};
    if (bytes > EDITORIAL_NOTICE_TEXT_MAX) abort();
    memcpy(&wanted.text_bytes, &bytes, sizeof wanted.text_bytes);
    memcpy(send_room, &wanted, sizeof wanted);
    memcpy(send_room + sizeof wanted, text, bytes);
    event.len = send_u32(sizeof wanted + bytes);
    send_hear(bench, &event);
}

void send_bench_tick(notice_send_bench *bench) {
    const clock_tick tick = {.at_s = SEND_BENCH_NOON, .asked_s = SEND_BENCH_NOON};
    const evtest_event event = {.kind = CHANNELS_CLOCK_TICK, .len = sizeof tick, .payload = &tick,
                                .time_us = SEND_BENCH_NOON * INT64_C(1000000)};
    send_step(bench, &event);
}

void send_bench_wanted(notice_send_bench *bench, uint32_t number, const char *text) {
    send_bench_write(bench, number, text);
    send_bench_tick(bench);
}

void send_bench_go(notice_send_bench *bench, const outcall_want *want, int64_t utc) {
    outcall_go start = {.starts = 1u, .start_by_us = (utc + 5) * 1000000, .deadline_us = (utc + 20) * 1000000, .call = want->call,
                     .service = want->service, .operation = want->operation, .budget_ms = want->budget_ms, .attempt = 1u};
    const evtest_event event = {.kind = CHANNELS_OUTCALL_GO, .len = sizeof start, .payload = &start, .time_us = utc * 1000000};
    if (want->service == 0u) return;
    memcpy(start.arg, want->arg, sizeof start.arg);
    bench->go_seq = evtest_next_seq(&bench->kit.bench);
    send_step(bench, &event);
}

void send_bench_answer(notice_send_bench *bench, const outcall_answered *answered, const char *body) {
    outcall_answered fixed = *answered;
    size_t bytes = body == NULL ? 0u : strlen(body);
    evtest_event event = {.kind = CHANNELS_OUTCALL_ANSWERED, .payload = send_room, .time_us = SEND_BENCH_NOON * INT64_C(1000000)};
    if (bytes > sizeof send_room - sizeof fixed) abort();
    if (fixed.go_seq == 0u) fixed.go_seq = bench->go_seq;
    if (fixed.go_seq == 0u) return;
    fixed.body_bytes = send_u32(bytes);
    memcpy(send_room, &fixed, sizeof fixed);
    if (bytes > 0u) memcpy(send_room + sizeof fixed, body, bytes);
    event.len = send_u32(sizeof fixed + bytes);
    send_step(bench, &event);
}

void send_bench_done(notice_send_bench *bench, uint8_t outcome) {
    outcall_done done = {.call = bench->want.call, .service = bench->want.service, .operation = bench->want.operation,
                         .outcome = outcome, .http_status = bench->result.http_status, .attempts = 1u};
    const evtest_event event = {.kind = CHANNELS_OUTCALL_DONE, .len = sizeof done, .payload = &done,
                                .time_us = SEND_BENCH_NOON * INT64_C(1000000)};
    if (bench->want.service == 0u) return;
    if (outcome == bench->result.outcome) memcpy(done.done_arg, bench->result.done_arg, sizeof done.done_arg);
    send_step(bench, &event);
}

void send_bench_flight(notice_send_bench *bench) {
    send_bench_open(bench);
    send_bench_set(bench, SEND_BENCH_CHAT, 1u);
    send_bench_wanted(bench, 1u, "Winter ball: not sent.");
    send_bench_go(bench, &bench->want, SEND_BENCH_NOON + 1);
}

const char *send_bench_body(const notice_send_bench *bench) {
    const outcall_request *fixed = &bench->fixed;
    return bench->request + fixed->method_bytes + fixed->host_bytes + fixed->path_bytes + fixed->type_bytes;
}

bool send_bench_find(const notice_send_bench *bench, const char *words) {
    size_t len = strlen(words);
    for (size_t place = 0u; place + len <= sizeof bench->request; place++) {
        if (memcmp(bench->request + place, words, len) == 0) return true;
    }
    return false;
}
