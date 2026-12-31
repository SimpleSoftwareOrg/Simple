#include "systems/front/shared/watchbook/tests/watchbook_kit.h"

#include <stdlib.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"

void watchbook_kit_fold(watchbook_state *book, const ev_head *head, const notify_watch *event, core_str_t tail) {
    static unsigned char payload[sizeof *event + 256];
    const ev_fold *fold = &watchbook_module.selectors[0].folds[head->kind == NOTIFY_WATCH_OVER ? 1 : 0];
    const ev_head whole = {.len = testfit_u32(sizeof *event + tail.len), .kind = head->kind, .seq = 1, .time_us = head->time_us};
    if (tail.len > sizeof payload - sizeof *event || fold->kind != head->kind) abort();
    memcpy(payload, event, sizeof *event);
    if (tail.len > 0) memcpy(payload + sizeof *event, tail.ptr, tail.len);
    fold->fold(book, &whole, payload);
}

void watchbook_kit_tell(watchbook_state *book, const watchbook_told *told) {
    const core_str_t name = core_str_from_cstr(told->subject);
    const ev_head head = {.kind = told->kind, .time_us = told->time_us};
    const notify_watch event = {.value = 7, .limit = 3, .rule = told->rule, .program = {1, 2, 3, 4, 5, 6}, .subject_bytes = testfit_u16(name.len)};
    watchbook_kit_fold(book, &head, &event, name);
}
