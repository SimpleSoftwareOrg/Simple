#include <stdio.h>
#include <string.h>

#include "tools/measure/parts/measureparts.h"

enum { MAIN_DONE = 0, MAIN_BROKEN = 1, MAIN_REFUSED = 2, MAIN_TEXT_BYTES = 16777216 };

static char main_text[MAIN_TEXT_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char main_arena[MEASUREPARTS_ARENA_BYTES];
static measureparts_list main_lists[2];

static bool write_file(void *context, const char *text, size_t length) {
    return fwrite(text, 1, length, context) == length;
}

static bool load(const char *path, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    bool whole = false;
    if (file != NULL) {
        *text = (core_str_t){main_text, fread(main_text, 1, sizeof main_text, file)};
        whole = ferror(file) == 0 && text->len < sizeof main_text;
        whole = fclose(file) == 0 && whole;
    }
    if (!whole) (void)fprintf(stderr, "measureparts: %s cannot be read or is too large\n", path);
    return whole;
}

static int judge(const char *path, measureparts_answer answer) {
    static const char *const words[] = {
        "fine", "no good JSON", "no message with components of the known form", "longer than 65,535 bytes",
        "more than 512 screens, 8,192 elements or the memory of one line", "the folder is no path inside of the repository",
        "not the form of a list of names",
    };
    if (answer.fault == MEASUREPARTS_GOOD) return MAIN_DONE;
    (void)fprintf(stderr, "measureparts: %s: line %u is refused: %s\n", path, answer.line, words[answer.fault]);
    return MAIN_REFUSED;
}

static int take_screens(core_arena_t *arena, const char *folder, const char *path) {
    core_str_t text;
    if (!load(path, &text)) return MAIN_BROKEN;
    return judge(path, measureparts_read_screens(&main_lists[0], arena, core_str_from_cstr(folder), text));
}

static int finish(bool written) {
    if (written && fflush(stdout) == 0) return MAIN_DONE;
    (void)fputs("measureparts: the output cannot be written\n", stderr);
    return MAIN_BROKEN;
}

static int run_list(int count, char **arguments) {
    measureparts_out complaints = {stderr, write_file};
    measureparts_out output = {stdout, write_file};
    core_arena_t arena;
    if (!core_arena_init(&arena, main_arena, sizeof main_arena)) return MAIN_BROKEN;
    measureparts_begin(&main_lists[0]);
    for (int index = 2; index < count; index += 2) {
        int result = take_screens(&arena, arguments[index], arguments[index + 1]);
        if (result != MAIN_DONE) return result;
    }
    if (main_lists[0].refusal_count == 0) return finish(measureparts_write(&main_lists[0], &output));
    return measureparts_write_refusals(&main_lists[0], &complaints) ? MAIN_REFUSED : MAIN_BROKEN;
}

static int run_diff(char **arguments) {
    measureparts_out output = {stdout, write_file};
    for (int index = 0; index < 2; index++) {
        core_str_t text;
        int result = MAIN_BROKEN;
        measureparts_begin(&main_lists[index]);
        if (load(arguments[index + 2], &text)) result = judge(arguments[index + 2], measureparts_read_list(&main_lists[index], text));
        if (result != MAIN_DONE) return result;
    }
    return finish(measureparts_write_changes(&main_lists[0], &main_lists[1], &output));
}

int main(int count, char **arguments) {
    if (count >= 4 && count % 2 == 0 && strcmp(arguments[1], "list") == 0) return run_list(count, arguments);
    if (count == 4 && strcmp(arguments[1], "diff") == 0) return run_diff(arguments);
    (void)fputs("usage: measureparts list FOLDER FILE [FOLDER FILE...]\n       measureparts diff OLD NEW\n", stderr);
    return MAIN_REFUSED;
}
