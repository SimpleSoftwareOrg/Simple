#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/factory_work/run/disk_page/disk_page.h"
#include "systems/factory_work/run/run_look/src/run_screen_data.h"
#include "systems/factory_work/run/run_say/run_say.h"

static const disk_words_view *disk_of(const run_screen_sight *sight) {
    return sight == NULL ? NULL : sight->disk;
}

bool run_screen_shown_disk(const run_screen_sight *sight) {
    const run_view *screen = sight == NULL ? NULL : sight->screen;
    return screen != NULL && screen->patch.open != 0u && screen->patch.what == RUN_SHOW_DISK;
}

disk_page_parts run_screen_disk_parts(const run_screen_sight *sight) {
    return disk_page_has(run_screen_shown_disk(sight) ? disk_of(sight) : NULL);
}

void run_screen_say_free(core_buf_t *into, const run_screen_sight *sight) {
    disk_page_free_text(into, disk_of(sight));
}

uint8_t run_screen_free_tone(core_buf_t *room, const run_screen_sight *sight) {
    return disk_page_free(room, disk_of(sight));
}

void run_screen_put_disk(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words) {
    if (run_screen_shown_disk(sight)) {
        disk_page_put(writer, disk_of(sight), words);
        return;
    }
    json_w_begin_object(writer);
    json_w_end_object(writer);
}
