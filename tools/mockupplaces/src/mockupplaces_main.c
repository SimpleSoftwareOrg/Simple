#include <stdio.h>

#include "tools/mockupplaces/mockupplaces.h"

enum { MAIN_TEXTS = 3, MAIN_FILES = MAIN_TEXTS + MOCKUPPLACES_CATALOGS, MAIN_FILE_BYTES = 131072, MAIN_ARENA_BYTES = 8388608 };
enum { MAIN_SOURCE_BYTES = 131072, MAIN_FAULT_BYTES = 4096 };

static char main_files[MAIN_FILES][MAIN_FILE_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char main_arena[MAIN_ARENA_BYTES];
static char main_source[MAIN_SOURCE_BYTES];
static char main_fault[MAIN_FAULT_BYTES];
static core_str_t main_texts[MAIN_FILES];

static bool main_read(const char *path, char *place, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) return false;
    size_t length = fread(place, 1, MAIN_FILE_BYTES, file);
    bool whole = ferror(file) == 0 && length < MAIN_FILE_BYTES;
    *text = (core_str_t){.ptr = place, .len = length};
    return fclose(file) == 0 && whole;
}

static bool main_say(FILE *stream, const core_buf_t *text) {
    size_t length = core_buf_len(text);
    return fwrite(core_buf_cstr(text), 1, length, stream) == length && fflush(stream) == 0;
}

static uint32_t main_inputs(int count, char **arguments) {
    uint32_t files = 0;
    if (count <= MAIN_TEXTS + 1 || count > MAIN_FILES + 1) return 0;
    for (int index = 1; index < count; index++, files++) {
        if (!main_read(arguments[index], main_files[files], &main_texts[files])) return 0;
    }
    return files;
}

static int main_usage(core_buf_t *fault) {
    core_buf_put_str(fault, core_str_from_cstr("usage: mockupplaces <common types> <basic extensions> <functions> <basic catalog> [catalog ...]\n"));
    (void)main_say(stderr, fault);
    return 2;
}

int main(int count, char **arguments) {
    core_arena_t arena;
    core_buf_t source;
    core_buf_t fault;
    if (!core_arena_init(&arena, main_arena, sizeof main_arena) || !core_buf_init(&source, main_source, sizeof main_source)) return 2;
    if (!core_buf_init(&fault, main_fault, sizeof main_fault)) return 2;
    uint32_t files = main_inputs(count, arguments);
    if (files == 0) return main_usage(&fault);
    mockupplaces_input input = {
        .common = main_texts[0],
        .extensions = main_texts[1],
        .functions = main_texts[2],
        .catalogs = &main_texts[MAIN_TEXTS],
        .arena = &arena,
        .catalog_count = files - MAIN_TEXTS,
    };
    if (mockupplaces_write(&input, &source, &fault)) return main_say(stdout, &source) ? 0 : 2;
    return main_say(stderr, &fault) ? 1 : 2;
}
