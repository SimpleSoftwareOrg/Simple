#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "rt/conv.h"
#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"

static run_screen_guard *place_for(run_view *screen, uint64_t run_id) {
    run_screen_guard *oldest = &screen->guards[0];
    for (uint32_t index = 0; index < RUN_SCREEN_GUARDS; index++) {
        if (screen->guards[index].run_id == run_id) return &screen->guards[index];
        if (screen->guards[index].run_id < oldest->run_id) oldest = &screen->guards[index];
    }
    return oldest;
}

static uint32_t whole_rows(ev_bytes rows) {
    uint32_t keep = rows.len < RUN_SCREEN_GUARD_MAX ? rows.len : RUN_SCREEN_GUARD_MAX;
    while (keep > 0u && rows.bytes[keep - 1u] != '\n') keep--;
    return keep;
}

void run_screen_view_on_guarded(run_view *screen, const ev_head *head, const run_patch_guarded *event, ev_bytes tail) {
    run_screen_guard *guard;
    (void)head;
    if (tail.len != event->rows_bytes || event->run_id == 0u) return;
    guard = place_for(screen, event->run_id);
    memset(guard, 0, sizeof *guard);
    guard->run_id = event->run_id;
    guard->files = conv_low_u16(event->files);
    guard->owner_files = conv_low_u16(event->owner_files);
    guard->unread_files = conv_low_u16(event->unread_files);
    guard->bytes = core_at_most_u16(whole_rows(tail), RUN_SCREEN_GUARD_MAX);
    if (guard->bytes > 0u) memcpy(guard->text, tail.bytes, guard->bytes);
}
