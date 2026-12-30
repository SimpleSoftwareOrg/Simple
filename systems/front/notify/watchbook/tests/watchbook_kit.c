#include "systems/front/notify/watchbook/tests/watchbook_kit.h"

#include <stdlib.h>
#include <string.h>

void watchbook_kit_fold(watchbook_state *book, uint16_t kind, int64_t time_us, const notify_watch *event, core_str_t tail) {
    static unsigned char payload[sizeof *event + 256];
    const ev_fold *fold = &watchbook_module.selectors[0].folds[kind == NOTIFY_WATCH_OVER ? 1 : 0];
    ev_head head = {.len = (sizeof *event + tail.len) & UINT32_MAX, .kind = kind, .seq = 1, .time_us = time_us};
    if (tail.len > sizeof payload - sizeof *event || fold->kind != kind) abort();
    memcpy(payload, event, sizeof *event);
    if (tail.len > 0) memcpy(payload + sizeof *event, tail.ptr, tail.len);
    fold->fold(book, &head, payload);
}

void watchbook_kit_tell(watchbook_state *book, uint16_t kind, int64_t time_us, uint8_t rule, const char *subject) {
    const core_str_t name = core_str_from_cstr(subject);
    const notify_watch event = {.value = 7, .limit = 3, .rule = rule, .program = {1, 2, 3, 4, 5, 6}, .subject_bytes = name.len & UINT16_MAX};
    watchbook_kit_fold(book, kind, time_us, &event, name);
}
