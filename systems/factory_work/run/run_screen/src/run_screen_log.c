#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "systems/factory_work/run/run_screen/run_screen.h"

enum { RUN_SCREEN_STDOUT_ROW = PROC_STREAM_STDOUT - 1 };

bool run_screen_live(const run_view *screen) {
    return screen != NULL && (screen->phase == RUN_SCREEN_STARTING || screen->phase == RUN_SCREEN_RUNNING);
}

bool run_screen_stoppable(const run_view *screen) {
    return run_screen_live(screen) && screen->stopping == 0u;
}

uint64_t run_screen_log_end(const run_view *screen) {
    return screen->log_first + screen->log_count;
}

uint64_t run_screen_total(const run_view *screen, const run_output_index *outputs) {
    const run_output_log *log;
    if (screen == NULL || outputs == NULL || screen->phase == RUN_SCREEN_IDLE) return 0;
    log = run_output_find(outputs, screen->run_id);
    if (log == NULL) return 0;
    return run_output_total(&log->streams[RUN_SCREEN_STDOUT_ROW]);
}

uint64_t run_screen_ask_from(const run_view *screen, uint64_t total) {
    uint64_t from = screen->next;
    if (total > RUN_OUTPUT_LINES_MAX && total - RUN_OUTPUT_LINES_MAX > from) from = total - RUN_OUTPUT_LINES_MAX;
    return from;
}

clockwake_need run_screen_need(const run_view *screen, const run_output_index *outputs) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    uint64_t total = run_screen_total(screen, outputs);
    if (total > 0u && total > run_screen_ask_from(screen, total)) need.seconds = RUN_SCREEN_ASK_S;
    return need;
}

void run_screen_begin(run_view *screen, uint64_t run_id) {
    uint32_t wake_s = screen->wake_s;
    memset(screen, 0, offsetof(run_view, text));
    screen->wake_s = wake_s;
    screen->run_id = run_id;
    screen->phase = RUN_SCREEN_STARTING;
}

static uint32_t line_bytes(const char *text, uint32_t used) {
    const char *end = memchr(text, '\n', used);
    if (end == NULL) return used;
    return ((size_t)(end - text) + 1u) & UINT32_MAX;
}

static void drop_first(run_view *screen, uint32_t lines) {
    uint32_t cut = 0;
    uint32_t dropped = 0;
    while (dropped < lines && cut < screen->text_bytes) {
        cut += line_bytes(screen->text + cut, screen->text_bytes - cut);
        dropped++;
    }
    memmove(screen->text, screen->text + cut, screen->text_bytes - cut);
    screen->text_bytes -= cut;
    screen->log_count -= dropped;
    screen->log_first += dropped;
}

static void restart_log(run_view *screen, uint64_t first) {
    screen->log_first = first;
    screen->log_count = 0;
    screen->text_bytes = 0;
}

static bool window_fits(const run_view *screen, const run_output_window *window) {
    if (screen->phase == RUN_SCREEN_IDLE || window->run_id != screen->run_id) return false;
    if (window->stream != PROC_STREAM_STDOUT || window->count > RUN_OUTPUT_LINES_MAX) return false;
    return window->text_bytes <= RUN_OUTPUT_TEXT_MAX;
}

static void skip_empty(run_view *screen, const run_output_window *window) {
    uint64_t next = window->first + 1u;
    if (window->status == RUN_OUTPUT_WHOLE) return;
    if (window->kept_from > next) next = window->kept_from;
    if (next > screen->next) screen->next = next;
}

static void keep_room(run_view *screen, const run_output_window *window) {
    uint32_t keep = RUN_OUTPUT_LINES_MAX - window->count;
    if (window->first != run_screen_log_end(screen)) restart_log(screen, window->first);
    if (screen->log_count > keep) drop_first(screen, screen->log_count - keep);
    if (screen->text_bytes > RUN_OUTPUT_TEXT_MAX - window->text_bytes) restart_log(screen, window->first);
}

void run_screen_merge(run_view *screen, const run_output_window *window, const unsigned char *text) {
    if (screen == NULL || window == NULL || text == NULL || !window_fits(screen, window)) return;
    if (window->total > screen->total) screen->total = window->total;
    if (window->count == 0u) {
        skip_empty(screen, window);
        return;
    }
    keep_room(screen, window);
    memcpy(screen->text + screen->text_bytes, text, window->text_bytes);
    screen->text_bytes += window->text_bytes;
    screen->log_count += window->count;
    screen->next = window->first + window->count;
}
