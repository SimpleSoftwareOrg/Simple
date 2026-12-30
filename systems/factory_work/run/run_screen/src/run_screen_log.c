#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_screen/run_screen.h"

enum { RUN_SCREEN_STREAM_ROW = RUN_SCREEN_STREAM - 1 };

bool run_screen_beats(const run_ledger_book *ledger) {
    if (ledger == NULL) return false;
    for (uint32_t index = 0; index < ledger->used && index < RUN_LEDGER_ROWS; index++) {
        const run_ledger_row *row = &ledger->rows[index];
        if (run_ledger_works(row) && row->ended_us == 0) return true;
    }
    return false;
}

const run_output_stream *run_screen_lines_of(const run_output_index *outputs, uint64_t run_id) {
    const run_output_log *log = outputs == NULL || run_id == 0u ? NULL : run_output_find(outputs, run_id);
    return log == NULL ? NULL : &log->streams[RUN_SCREEN_STREAM_ROW];
}

uint64_t run_screen_total_of(const run_output_index *outputs, uint64_t run_id) {
    return run_output_total(run_screen_lines_of(outputs, run_id));
}

uint64_t run_screen_total(const run_view *screen, const run_output_index *outputs) {
    return run_screen_total_of(outputs, run_screen_followed(screen));
}

uint64_t run_screen_ask_from(const run_view *screen, uint64_t total) {
    uint64_t from = screen->next;
    if (total > RUN_OUTPUT_LINES_MAX && total - RUN_OUTPUT_LINES_MAX > from) from = total - RUN_OUTPUT_LINES_MAX;
    return from;
}

clockwake_need run_screen_disk_need(const run_view *screen) {
    bool open = screen != NULL && screen->patch.open != 0u && screen->patch.what == RUN_SHOW_DISK;
    return (clockwake_need){.seconds = open ? RUN_SCREEN_DISK_S : 0u, .data_time = false};
}

clockwake_need run_screen_need(const run_view *screen, const run_output_index *outputs, const run_ledger_book *ledger) {
    clockwake_need need = {.seconds = run_screen_beats(ledger) ? RUN_SCREEN_BEAT_S : 0u, .data_time = false};
    uint64_t total = run_screen_total(screen, outputs);
    if (total > 0u && total > run_screen_ask_from(screen, total)) need.seconds = RUN_SCREEN_ASK_S;
    return clockwake_least(need, run_screen_disk_need(screen));
}

void run_screen_begin(run_view *screen, uint64_t run_id) {
    uint32_t wake_s = screen->wake_s;
    memset(screen, 0, offsetof(run_view, rows));
    screen->wake_s = wake_s;
    screen->run_id = run_id;
    if (screen->patch.what != RUN_SHOW_DISK) screen->patch.open = 0;
}

void run_screen_keep_rows(run_view *screen, const char *rows, uint32_t len) {
    uint32_t keep = len;
    if (keep > RUN_SCREEN_ROWS_MAX) {
        keep = RUN_SCREEN_ROWS_MAX;
        while (keep > 0u && rows[keep - 1u] != '\n') keep--;
    }
    if (keep > 0u) memcpy(screen->rows, rows, keep);
    screen->rows_bytes = keep;
}

static uint32_t line_bytes(const char *text, uint32_t used) {
    const char *end = memchr(text, '\n', used);
    if (end == NULL) return used;
    return core_at_most_u32((size_t)(end - text) + 1u, used);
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

void run_screen_turn(run_view *screen, uint64_t before) {
    if (run_screen_followed(screen) == before) return;
    restart_log(screen, 0);
    screen->next = 0;
    screen->total = 0;
}

static bool window_fits(const run_view *screen, const run_output_window *window) {
    if (window->run_id == 0u || window->run_id != run_screen_followed(screen)) return false;
    if (window->stream != RUN_SCREEN_STREAM || window->count > RUN_OUTPUT_LINES_MAX) return false;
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
