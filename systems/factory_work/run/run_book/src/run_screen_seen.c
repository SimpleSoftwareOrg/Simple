#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_book/run_book_screen.h"

uint64_t run_screen_log_end(const run_view *screen) {
    return screen->log_first + screen->log_count;
}

static bool is_counted(const run_screen_patch *patch) {
    if (patch->status != RUN_SHOW_WHOLE) return false;
    return patch->part < patch->parts && patch->read.parts >= patch->parts;
}

bool run_screen_shows(const run_view *screen, const run_ledger_row *row) {
    if (screen == NULL || row == NULL || screen->patch.open == 0u || screen->patch.what != RUN_SHOW_PATCH) return false;
    if (screen->patch.run_id != row->run_id || screen->patch.bytes != row->patch_bytes) return false;
    return memcmp(screen->patch.hash, row->patch, sizeof screen->patch.hash) == 0;
}

bool run_screen_opened(const run_view *screen, const run_ledger_row *row) {
    return run_screen_shows(screen, row) && is_counted(&screen->patch);
}
