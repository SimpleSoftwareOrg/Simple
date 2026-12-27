#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_book/run_book_screen.h"

uint64_t run_screen_log_end(const run_view *screen) {
    return screen->log_first + screen->log_count;
}

bool run_screen_reads_log(const run_view *screen) {
    return screen != NULL && screen->patch.open != 0u && screen->patch.what == RUN_SHOW_LOG;
}

uint64_t run_screen_followed(const run_view *screen) {
    if (screen == NULL) return 0;
    return run_screen_reads_log(screen) ? screen->patch.run_id : screen->run_id;
}

const run_screen_guard *run_screen_guard_of(const run_view *screen, uint64_t run_id) {
    if (screen == NULL || run_id == 0u) return NULL;
    for (uint32_t index = 0; index < RUN_SCREEN_GUARDS; index++) {
        if (screen->guards[index].run_id == run_id) return &screen->guards[index];
    }
    return NULL;
}

const run_screen_note *run_screen_note_of(const run_view *screen, uint64_t run_id) {
    if (screen == NULL || run_id == 0u) return NULL;
    for (uint32_t index = 0; index < RUN_SCREEN_NOTES; index++) {
        if (screen->notes[index].run_id == run_id) return &screen->notes[index];
    }
    return NULL;
}

bool run_screen_note_withheld(const run_ledger_row *row) {
    if (row == NULL || row->stage != RUN_STAGE_BRIEF) return false;
    return row->reason == RUN_BRIEF_WHY_SECRET || row->reason == RUN_BRIEF_WHY_UNCHECKED;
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
