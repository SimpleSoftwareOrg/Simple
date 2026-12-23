#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/disk_words/disk_words.h"
#include "systems/factory_work/run/run_disk/run_disk.h"

disk_words_view run_disk_view(const run_disk_state *state, int64_t now_us) {
    const run_disk_look *look = state == NULL ? NULL : &state->look;
    if (look == NULL) return (disk_words_view){.book = NULL, .now_us = now_us};
    return (disk_words_view){.book = &state->book, .now_us = now_us > look->last_read_us ? now_us : look->last_read_us,
                             .last_read_us = look->last_read_us, .watch = look->watch, .failures = look->failures,
                             .looking = look->step_run != 0u ? 1u : 0u};
}
