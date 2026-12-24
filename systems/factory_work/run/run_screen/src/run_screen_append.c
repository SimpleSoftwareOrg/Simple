#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_screen/run_screen_look.h"

static viewlog_text viewlog_of(const run_view *screen) {
    const run_screen_patch *patch = &screen->patch;
    if (patch->open == 0u || run_screen_reads_log(screen)) {
        return (viewlog_text){.key = run_screen_followed(screen), .first = screen->log_first, .end = run_screen_log_end(screen),
                            .text = screen->text, .bytes = screen->text_bytes};
    }
    return (viewlog_text){.key = patch->key, .end = patch->rows, .text = patch->text, .bytes = patch->text_bytes, .plain = true};
}

run_screen_said run_screen_append(const run_view *view, run_screen_cursor *cursor, run_screen_out *out) {
    viewlog_text viewlog = {.key = 0};
    if (view != NULL) viewlog = viewlog_of(view);
    return viewlog_append(view == NULL ? NULL : &viewlog, cursor, out);
}

void run_screen_forget(run_screen_cursor *cursor) {
    viewlog_forget(cursor);
}
