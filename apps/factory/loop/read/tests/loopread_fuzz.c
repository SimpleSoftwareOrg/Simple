#include <stdlib.h>

#include "apps/factory/loop/read/loopevent.h"
#include "apps/factory/loop/read/loopread.h"
#include "apps/factory/loop/read/looprules.h"

enum { LOOPREAD_FUZZ_ARENA = 1048576, LOOPREAD_FUZZ_TEXT = 262144 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static loopread_rows loopread_fuzz_rows;
static loopread_view loopread_fuzz_view;
static char loopread_fuzz_text[LOOPREAD_FUZZ_TEXT];
static char loopread_fuzz_again[LOOPREAD_FUZZ_TEXT];
static _Alignas(64) unsigned char loopread_fuzz_memory[LOOPREAD_FUZZ_ARENA];

static bool loopread_fuzz_event(core_str_t text, char *into, core_str_t *line) {
    core_arena_t arena;
    core_buf_t buffer;
    loopevent event;
    (void)core_arena_init(&arena, loopread_fuzz_memory, sizeof loopread_fuzz_memory);
    (void)core_buf_init(&buffer, into, LOOPREAD_FUZZ_TEXT);
    if (!loopevent_read(&arena, text, &event) || event.what == LOOPEVENT_WHATS) return false;
    if (!loopevent_write(&event, &buffer)) return false;
    *line = core_buf_str(&buffer);
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const core_str_t text = {(const char *)data, size};
    core_str_t line;
    core_str_t again;
    (void)loopread_runs(text, LOOPREAD_FIRST_PROJECT, &loopread_fuzz_rows);
    if (loopread_fuzz_rows.count > LOOPREAD_ROWS) abort();
    loopread_run(text, &loopread_fuzz_view);
    if (looprules_ending(&loopread_fuzz_view) == LOOPRULES_GOOD && loopread_fuzz_view.hash.len != LOOPREAD_HASH_BYTES) abort();
    if (!loopread_fuzz_event(text, loopread_fuzz_text, &line)) return 0;
    if (!loopread_fuzz_event(line, loopread_fuzz_again, &again) || !core_str_eq(line, again)) abort();
    return 0;
}
