#include <stdio.h>

#include "tools/screenparts/screenparts.h"

enum { MAIN_FILE_BYTES = 262144, MAIN_ARENA_BYTES = 4194304, MAIN_SOURCE_BYTES = 65536, MAIN_FAULT_BYTES = 4096, MAIN_FILES = 5 };

static char main_files[MAIN_FILES][MAIN_FILE_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char main_arena[MAIN_ARENA_BYTES];
static char main_source[MAIN_SOURCE_BYTES];
static char main_fault[MAIN_FAULT_BYTES];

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

static bool main_inputs(int count, char **arguments, core_str_t *texts) {
    if (count != MAIN_FILES + 1) return false;
    for (int index = 0; index < MAIN_FILES; index++) {
        if (!main_read(arguments[index + 1], main_files[index], &texts[index])) return false;
    }
    return true;
}

static int main_usage(core_buf_t *fault) {
    core_buf_put_str(fault, core_str_from_cstr("usage: screenparts <basic catalog.json> <table catalog.json> <form catalog.json> <chart catalog.json> "
                                                 "<parts.json>\n"));
    main_say(stderr, fault);
    return 2;
}

int main(int count, char **arguments) {
    core_str_t texts[MAIN_FILES] = {0};
    core_arena_t arena;
    core_buf_t source;
    core_buf_t fault;
    if (!core_arena_init(&arena, main_arena, sizeof main_arena) || !core_buf_init(&source, main_source, sizeof main_source)) return 2;
    if (!core_buf_init(&fault, main_fault, sizeof main_fault)) return 2;
    if (!main_inputs(count, arguments, texts)) return main_usage(&fault);
    screenparts_input input = {.basic = texts[0], .extra = texts[1], .form = texts[2], .chart = texts[3], .selection = texts[4], .arena = &arena};
    if (screenparts_write(&input, &source, &fault)) return main_say(stdout, &source) ? 0 : 2;
    return main_say(stderr, &fault) ? 1 : 2;
}
