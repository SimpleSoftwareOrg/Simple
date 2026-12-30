#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/messages/tests/messages_bench.h"

enum { AREA_BYTES = 65536, STEP_BYTES = 16384, JOURNAL_BYTES = 4194304, USEC_PER_SEC = 1000000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static messages_state state_store;
static evtest_kit kit;
static simclock_t sim_clock;

static const ev_instance instances[] = {
    {.module = &messages_module, .state = &state_store, .state_bytes = sizeof state_store},
};

static const ev_subsystem subsystem = {
    .name = "mail", .catalog = &mail_catalog, .instances = instances, .instance_count = 1};

static const ev_kind_ref inputs[] = {
    {MAIL_RECEIVE_MESSAGE, &mail_receive_message_entry},
    {MAIL_RECEIVE_WINDOW, &mail_receive_window_entry},
    {MAIL_MARK_SEEN, &mail_mark_seen_entry},
    {MAIL_MARK_ANSWERED, &mail_mark_answered_entry},
    {MAIL_MARK_DROPPED, &mail_mark_dropped_entry},
    {MAIL_SET_RETENTION, &mail_set_retention_entry},
    {MAIL_CLOCK_TICK, &clock_tick_entry},
};

bool messages_bench_open(void) {
    evtest_config config = {.system_name = "inbox", .subsystem = &subsystem, .foreign = &inbox_foreign,
                            .module = "mail.messages", .area = area, .area_bytes = sizeof area,
                            .system_number = MAIL_SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    memset(&state_store, 0, sizeof state_store);
    messages_bench_reset_clock(BENCH_BASE_UTC);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

void messages_bench_reset_clock(int64_t utc_sec) {
    simclock_init(&sim_clock, 1);
    simclock_wall_set(&sim_clock, utc_sec, 0);
}

void messages_bench_advance_seconds(uint64_t seconds) {
    simclock_advance(&sim_clock, seconds * 1000U);
}

int64_t messages_bench_now_sec(void) {
    ports_wall_time_t now = {0};
    testfit_sure(simclock_wall_now(&sim_clock, &now) == PORTS_WALL_OK);
    return now.sec;
}

evtest_kit *messages_bench_kit(void) {
    return &kit;
}

const mail_messages_book *messages_bench_book(void) {
    return &state_store.book;
}

messages_state *messages_bench_state_mut(void) {
    return &state_store;
}

bool messages_bench_refold(void) {
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

bool messages_bench_preset(const mail_messages_book *book) {
    return evtest_kit_preset(&kit, "mail.messages", book, sizeof *book) == EVTEST_OK;
}

bool messages_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload,
                          .time_us = messages_bench_now_sec() * USEC_PER_SEC, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

void messages_bench_hash(uint8_t out[MAIL_HASH_BYTES], uint8_t tag, uint32_t number) {
    memset(out, 0, MAIL_HASH_BYTES);
    out[0] = tag;
    memcpy(out + 12, &number, sizeof number);
    memcpy(out + 28, &number, sizeof number);
}

mail_receive_message messages_bench_make_receive(uint8_t channel, uint32_t ext_num, uint32_t thread_num, uint32_t text_num) {
    mail_receive_message req;
    memset(&req, 0, sizeof req);
    req.channel = channel;
    req.text_bytes = 128;
    messages_bench_hash(req.ext_id_hash, 0xE1, ext_num);
    messages_bench_hash(req.thread_key_hash, 0x7A, thread_num);
    messages_bench_hash(req.text_hash, 0xB0, text_num);
    messages_bench_hash(req.sender_hash, 0x5E, ext_num);
    return req;
}

bool messages_bench_receive(const mail_receive_message *req) {
    evtest_event event = {.kind = MAIL_RECEIVE_MESSAGE, .len = sizeof *req, .payload = req,
                          .time_us = messages_bench_now_sec() * USEC_PER_SEC, .stored = false};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

bool messages_bench_receive_window(uint8_t channel, const uint8_t ext_hash[MAIL_HASH_BYTES], int64_t closes_utc) {
    mail_receive_window req;
    evtest_event event;
    memset(&req, 0, sizeof req);
    memcpy(req.ext_id_hash, ext_hash, MAIL_HASH_BYTES);
    req.window_closes_utc = closes_utc;
    req.channel = channel;
    event = (evtest_event){.kind = MAIL_RECEIVE_WINDOW, .len = sizeof req, .payload = &req,
                           .time_us = messages_bench_now_sec() * USEC_PER_SEC, .stored = false};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

bool messages_bench_mark(uint16_t kind, const uint8_t message_id[MAIL_ID_BYTES], uint32_t person) {
    mail_mark_state req = {.person = person};
    memcpy(req.message_id, message_id, MAIL_ID_BYTES);
    evtest_event event = {.kind = kind, .len = sizeof req, .payload = &req,
                          .time_us = messages_bench_now_sec() * USEC_PER_SEC, .stored = false};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

bool messages_bench_set_retention(uint8_t channel, uint16_t open_days, uint16_t closed_days) {
    mail_retention_set req = {.open_days = open_days, .closed_days = closed_days, .channel = channel};
    evtest_event event = {.kind = MAIL_SET_RETENTION, .len = sizeof req, .payload = &req,
                          .time_us = messages_bench_now_sec() * USEC_PER_SEC, .stored = false};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

bool messages_bench_tick(void) {
    int64_t now = messages_bench_now_sec();
    if (now < 0 || now > (int64_t)UINT32_MAX) return false;
    uint32_t now_s = 0;
    memcpy(&now_s, &now, sizeof now_s);
    clock_tick tick = {.at_s = now_s, .asked_s = now_s};
    evtest_event event = {.kind = MAIL_CLOCK_TICK, .len = sizeof tick, .payload = &tick,
                          .time_us = now * USEC_PER_SEC, .stored = false};
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

uint32_t messages_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t messages_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

const unsigned char *messages_bench_output_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return NULL;
    return payload;
}

bool messages_bench_id_for(const mail_receive_message *req, uint8_t out_id[MAIL_ID_BYTES]) {
    return mail_messages_derive_id(req->channel, req->ext_id_hash, req->thread_key_hash, out_id);
}

bool messages_bench_thread_id_for(const mail_receive_message *req, uint8_t out_id[MAIL_ID_BYTES]) {
    return mail_messages_derive_thread_id(req->channel, req->thread_key_hash, out_id);
}
