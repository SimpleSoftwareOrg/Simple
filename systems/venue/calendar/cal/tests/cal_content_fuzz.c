#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/calendar/cal/cal.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_calendar_content/venue_calendar_content.h"

enum { FUZZ_CAP = 16000, FUZZ_HEAD = 2, FUZZ_OUT_CAP = 16384 };

static venue_calendar_calendar calendar_state;
static venue_calendar_content content_state;
static unsigned char payload[FUZZ_CAP];
static unsigned char emitted[FUZZ_OUT_CAP];

static uint16_t emitted_kind;
static uint32_t emitted_len;

static unsigned char *fuzz_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    (void)out;
    if (length > sizeof emitted) return NULL;
    emitted_kind = kind;
    emitted_len = length;
    return emitted;
}

static void fuzz_commit(ev_out *out) {
    const ev_selector *selector = &venue_calendar_content_module.selectors[0];
    ev_head head = {.len = emitted_len, .kind = emitted_kind, .seq = 1u, .time_us = 1};
    (void)out;
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != emitted_kind) continue;
        if (emitted_len >= selector->folds[index].least) selector->folds[index].fold(&content_state, &head, emitted);
        return;
    }
}

static const ev_handler *find_handler(uint16_t kind) {
    for (uint16_t index = 0; index < cal_module.handler_count; index++) {
        if (cal_module.handlers[index].kind == kind) return &cal_module.handlers[index];
    }
    return NULL;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const ev_out_ops fuzz_out_ops = {.reserve = fuzz_reserve, .commit = fuzz_commit};

static void step_one(uint16_t kind, uint32_t length) {
    const ev_handler *handler = find_handler(kind);
    ev_view_read reads[2];
    ev_view view;
    ev_out out = {.ops = &fuzz_out_ops};
    ev_head head = {.len = length, .kind = kind, .seq = 1u, .time_us = 1};
    uint32_t tail_bytes;
    if (handler == NULL || length < handler->least) return;
    tail_bytes = length - handler->least;
    reads[0] = (ev_view_read){.state = &calendar_state, .bytes = sizeof calendar_state};
    reads[1] = (ev_view_read){.state = &content_state, .bytes = sizeof content_state};
    view = (ev_view){.reads = reads, .read_count = 2u, .tail = tail_bytes > 0u ? payload + handler->least : NULL,
                     .tail_bytes = tail_bytes};
    handler->handle(&view, &head, payload, &out);
}

static void run_two_steps(uint16_t kind, uint32_t length) {
    memset(&calendar_state, 0, sizeof calendar_state);
    memset(&content_state, 0, sizeof content_state);
    step_one(kind, length);
    step_one(kind, length);
}

static void run_zero_tails(void) {
    static const uint16_t kinds[3] = {CALENDAR_PUT_CONTENT, CALENDAR_PUT_TICKETS, CALENDAR_PUT_IMAGES};
    for (size_t idx = 0; idx < 3u; idx++) {
        const ev_handler *handler = find_handler(kinds[idx]);
        if (handler == NULL) continue;
        memset(payload, 0, handler->least);
        run_two_steps(kinds[idx], handler->least);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint16_t kinds[3] = {CALENDAR_PUT_CONTENT, CALENDAR_PUT_TICKETS, CALENDAR_PUT_IMAGES};
    const ev_handler *handler;
    uint32_t length;
    if (size <= FUZZ_HEAD) {
        run_zero_tails();
        return 0;
    }
    handler = find_handler(kinds[data[0] % 3u]);
    if (handler == NULL) return 0;
    length = (uint32_t)(size - FUZZ_HEAD > FUZZ_CAP ? FUZZ_CAP : size - FUZZ_HEAD);
    memset(payload, 0, handler->least);
    memcpy(payload, data + FUZZ_HEAD, length);
    run_two_steps(handler->kind, data[1] == 0u ? handler->least : length);
    return 0;
}
