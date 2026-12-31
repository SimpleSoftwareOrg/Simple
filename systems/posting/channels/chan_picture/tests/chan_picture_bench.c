#include "lib/sim/testfit/testfit.h"
#include "systems/posting/channels/chan_picture/tests/chan_picture_bench.h"

#include <stdlib.h>
#include <string.h>

#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_pictures/tests/posting_pictures_kit.h"

enum { PIC_BENCH_AREA = 262144, PIC_BENCH_POST = 9, PIC_BENCH_BASE_ROOM = 64 };

static uint64_t pic_content_seq;

const char PIC_BENCH_STORE[] = "https://media.example.test/";

static const char PIC_NAMES[] = "abcdefgh";

static chan_picture_state pic_state;
static posting_content_state pic_content;
static _Alignas(16) unsigned char pic_area[PIC_BENCH_AREA];
static _Alignas(16) unsigned char pic_journal[PIC_BENCH_JOURNAL];
static _Alignas(16) chan_picture_scratch pic_scratch;

static const ev_selector pic_content_selectors[] = {
    {.name = "posting.content", .offset = 0, .bytes = sizeof(posting_content_state), .folds = NULL, .fold_count = 0},
};
static const ev_module pic_content_module = {.name = "posting.content", .selectors = pic_content_selectors, .selector_count = 1,
                                             .state_bytes = sizeof(posting_content_state)};
static const ev_instance pic_instances[] = {{.module = &chan_picture_module, .state = &pic_state, .state_bytes = sizeof pic_state}};
static const ev_instance pic_shared[] = {{.module = &pic_content_module, .state = &pic_content, .state_bytes = sizeof pic_content}};
static const ev_subsystem pic_subsystem = {.name = "channels", .catalog = &channels_catalog, .instances = pic_instances,
                                           .instance_count = 1};
static const ev_kind_ref pic_inputs[] = {{CHANNELS_OUTCALL_GO, &outcall_go_entry}, {CHANNELS_OUTCALL_ANSWERED, &outcall_answered_entry},
                                         {CHANNELS_OUTCALL_DONE, &outcall_done_entry}, {CHANNELS_CLOCK_TICK, &clock_tick_entry},
                                         {CHANNELS_PICTURE_WANTED, &channels_picture_wanted_entry}};

void pic_bench_open(pic_bench *bench) {
    evwire_report report;
    evtest_config cfg = {.system_name = "posting", .subsystem = &pic_subsystem, .shared = pic_shared, .shared_count = 1,
                         .module = "channels.picture", .area = pic_area, .area_bytes = sizeof pic_area,
                         .scratch = &pic_scratch, .scratch_bytes = sizeof pic_scratch, .system_number = 1u};
    evtest_kit_config extra = {.journal = pic_journal, .journal_bytes = sizeof pic_journal, .step_bytes = PIC_BENCH_STEP,
                               .inputs = pic_inputs, .input_count = 5};
    memset(bench, 0, sizeof *bench);
    memset(&pic_state, 0, sizeof pic_state);
    memset(&pic_content, 0, sizeof pic_content);
    bench->utc = PIC_BENCH_NOON;
    if (evtest_kit_open(&bench->kit, &cfg, &extra, &report) != EVTEST_OK) abort();
}

void pic_bench_restart(pic_bench *bench) {
    if (evtest_kit_refold(&bench->kit) != EVTEST_OK) abort();
}

static void pic_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    const ev_head head = {.len = len, .kind = kind, .time_us = (PIC_BENCH_NOON - 100) * INT64_C(1000000), .seq = ++pic_content_seq};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind && len >= fold->least) fold->fold(&pic_content, &head, payload);
    }
}

void pic_bench_base(const char *base) {
    static _Alignas(8) unsigned char room[sizeof(editorial_image_base_set) + PIC_BENCH_BASE_ROOM];
    size_t bytes = strlen(base);
    editorial_image_base_set fact = {0};
    if (bytes > PIC_BENCH_BASE_ROOM) abort();
    memcpy(&fact.base_bytes, &bytes, sizeof fact.base_bytes);
    memcpy(room, &fact, sizeof fact);
    memcpy(room + sizeof fact, base, bytes);
    pic_fold(EDITORIAL_IMAGE_BASE_SET, room, testfit_u32(sizeof fact + bytes));
}

static void pic_post(const uint8_t event_id[EDITORIAL_ID_BYTES], uint8_t count) {
    static _Alignas(8) unsigned char room[sizeof(editorial_post_drafted) + 7];
    editorial_post_drafted fact = {.revision = 1u, .text_bytes = 7, .channel = 1, .brand = 1, .image_count = count, .lang = {'e', 'n'}};
    memset(fact.post_id, PIC_BENCH_POST, sizeof fact.post_id);
    memcpy(fact.event_id, event_id, sizeof fact.event_id);
    for (uint8_t slot = 0; slot < count; slot++) fact.images[(size_t)slot * EDITORIAL_IMAGE_NAME_BYTES] = PIC_NAMES[slot];
    memcpy(room, &fact, sizeof fact);
    memcpy(room + sizeof fact, "Evening", 7);
    pic_fold(EDITORIAL_POST_DRAFTED, room, sizeof room);
}

static void pic_messages(void) {
    for (uint8_t slot = 0; slot < CHANNELS_CHANNELS_MAX; slot++) {
        posting_book_pub *pub = &pic_content.pubs[slot];
        pub->used = 1u;
        pub->channel = 1u;
        pub->revision = 1u;
        memset(pub->pub_id, slot + 1, sizeof pub->pub_id);
        memset(pub->post_id, PIC_BENCH_POST, sizeof pub->post_id);
    }
}

void pic_bench_pictures(const char *const *addresses, uint8_t count) {
    static pictures_kit_list list;
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, 1, false);
    pic_bench_base(PIC_BENCH_STORE);
    pic_post(event_id, count);
    pictures_kit_start(&list, event_id);
    for (uint8_t index = 0; index < count; index++) {
        const char name[2] = {PIC_NAMES[index], 0};
        pictures_kit_add(&list, name, addresses[index]);
    }
    pic_fold(EDITORIAL_POST_IMAGES_SET, list.bytes, list.len);
    pic_messages();
}

static void pic_take_request(pic_bench *bench, const ev_head *head, const unsigned char *payload) {
    size_t bytes = head->len - OUTCALL_REQUEST_HEADERS_BYTES;
    if (head->len < OUTCALL_REQUEST_HEADERS_BYTES || bytes >= sizeof bench->request) abort();
    memset(bench->request, 0, sizeof bench->request);
    memcpy(&bench->fixed, payload, sizeof bench->fixed);
    memcpy(bench->request, payload + sizeof bench->fixed, bytes);
    bench->requests += 1u;
}

static void pic_take_one(pic_bench *bench, const ev_head *head, const unsigned char *payload) {
    if (head->kind == CHANNELS_OUTCALL_REQUEST_HEADERS) pic_take_request(bench, head, payload);
    if (head->kind == CHANNELS_OUTCALL_WANT) {
        memcpy(&bench->want, payload, sizeof bench->want);
        bench->wants += 1u;
    }
    if (head->kind == CHANNELS_OUTCALL_RESULT) {
        memcpy(&bench->result, payload, sizeof bench->result);
        bench->results += 1u;
    }
    if (head->kind == CHANNELS_PICTURE_SAID) {
        memcpy(&bench->said, payload, sizeof bench->said);
        bench->saids += 1u;
    }
}

static void pic_step(pic_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    const evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench->utc * 1000000};
    if (evtest_kit_step(&bench->kit, &event) != EVTEST_OK) abort();
    for (uint32_t index = 0; index < evtest_output_count(&bench->kit.bench); index++) {
        const unsigned char *bytes = NULL;
        ev_head head;
        if (evtest_output(&bench->kit.bench, index, &head, &bytes)) pic_take_one(bench, &head, bytes);
    }
    if (evtest_kit_fold_outputs(&bench->kit) != EVTEST_OK) abort();
}

void pic_bench_wanted(pic_bench *bench, uint8_t channel, uint8_t pub) {
    channels_picture_wanted wanted = {.since_utc = PIC_BENCH_NOON - 1, .channel = channel};
    memset(wanted.pub_id, pub, sizeof wanted.pub_id);
    pic_step(bench, CHANNELS_PICTURE_WANTED, &wanted, sizeof wanted);
}

void pic_bench_tick(pic_bench *bench, uint32_t advance_s) {
    clock_tick tick = {0};
    bench->utc += advance_s;
    tick.at_s = testfit_signed_u32(bench->utc);
    tick.asked_s = tick.at_s;
    pic_step(bench, CHANNELS_CLOCK_TICK, &tick, sizeof tick);
}

void pic_bench_go(pic_bench *bench, const outcall_want *want) {
    outcall_go start = {.starts = 1u, .start_by_us = (bench->utc + 5) * 1000000, .deadline_us = (bench->utc + 20) * 1000000,
                        .call = want->call, .service = want->service, .operation = want->operation, .budget_ms = want->budget_ms,
                        .attempt = 1u};
    memcpy(start.arg, want->arg, sizeof start.arg);
    bench->go_seq = evtest_next_seq(&bench->kit.bench);
    pic_step(bench, CHANNELS_OUTCALL_GO, &start, sizeof start);
}

void pic_bench_answer(pic_bench *bench, uint16_t status, uint8_t outcome) {
    outcall_answered answered = {.go_seq = bench->go_seq, .status = status, .outcome = outcome, .exchanged = status != 0u ? 1u : 0u};
    pic_step(bench, CHANNELS_OUTCALL_ANSWERED, &answered, sizeof answered);
}

void pic_bench_done(pic_bench *bench, uint8_t outcome) {
    outcall_done done = {.call = bench->want.call, .service = bench->want.service, .operation = bench->want.operation,
                         .outcome = outcome, .http_status = bench->result.http_status, .attempts = 1u};
    if (outcome == bench->result.outcome) memcpy(done.done_arg, bench->result.done_arg, sizeof done.done_arg);
    pic_step(bench, CHANNELS_OUTCALL_DONE, &done, sizeof done);
}

void pic_bench_round(pic_bench *bench, uint16_t status) {
    pic_bench_tick(bench, 1u);
    pic_bench_go(bench, &bench->want);
    pic_bench_answer(bench, status, 0u);
    pic_bench_done(bench, bench->result.outcome);
}

bool pic_bench_find(const pic_bench *bench, const char *words) {
    size_t len = strlen(words);
    for (size_t place = 0u; place + len <= sizeof bench->request; place++) {
        if (memcmp(bench->request + place, words, len) == 0) return true;
    }
    return false;
}
