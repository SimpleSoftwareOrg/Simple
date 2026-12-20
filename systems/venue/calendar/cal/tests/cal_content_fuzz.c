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

static unsigned char *fuzz_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    (void)out;
    (void)kind;
    if (length > sizeof emitted) return NULL;
    return emitted;
}

static void fuzz_commit(ev_out *out) {
    (void)out;
}

static const ev_handler *find_handler(uint16_t kind) {
    for (uint16_t index = 0; index < cal_module.handler_count; index++) {
        if (cal_module.handlers[index].kind == kind) return &cal_module.handlers[index];
    }
    return NULL;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void run_one_input(uint16_t kind, uint32_t length) {
    const ev_handler *handler = find_handler(kind);
    ev_view_read reads[2];
    ev_view view;
    ev_out out = {.reserve = fuzz_reserve, .commit = fuzz_commit};
    ev_head head = {.len = length, .kind = kind, .seq = 1u, .time_us = 1};
    if (handler == NULL || length < handler->least) return;
    memset(&calendar_state, 0, sizeof calendar_state);
    memset(&content_state, 0, sizeof content_state);
    reads[0] = (ev_view_read){.state = &calendar_state, .bytes = sizeof calendar_state};
    reads[1] = (ev_view_read){.state = &content_state, .bytes = sizeof content_state};
    view = (ev_view){.reads = reads, .read_count = 2u, .tail = payload + handler->least,
                     .tail_bytes = length - handler->least};
    handler->handle(&view, &head, payload, &out);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint16_t kinds[3] = {CALENDAR_PUT_CONTENT, CALENDAR_PUT_TICKETS, CALENDAR_PUT_IMAGES};
    uint32_t length;
    if (size < FUZZ_HEAD) return 0;
    length = (uint32_t)(size - FUZZ_HEAD > FUZZ_CAP ? FUZZ_CAP : size - FUZZ_HEAD);
    memcpy(payload, data + FUZZ_HEAD, length);
    run_one_input(kinds[data[0] % 3u], length);
    return 0;
}
