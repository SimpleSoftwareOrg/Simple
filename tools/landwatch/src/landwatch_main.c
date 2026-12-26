#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "tools/landwatch/landwatch.h"

enum { EXIT_USAGE = 1, EXIT_INPUT = 2, EXIT_NOT_REACHED = 3, EXIT_OUTPUT = 6, ARGUMENTS = 4, FILE_BYTES = 4194304 };

static char main_texts[ARGUMENTS - 1][FILE_BYTES];
static landwatch main_watch;

static bool write_file(void *context, const char *text, size_t length) {
    return fwrite(text, 1, length, context) == length;
}

static bool load(const char *path, char *into, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    bool whole = false;
    if (file != NULL) {
        *text = (core_str_t){into, fread(into, 1, FILE_BYTES, file)};
        whole = ferror(file) == 0 && text->len < FILE_BYTES;
        whole = fclose(file) == 0 && whole;
    }
    if (!whole) (void)fprintf(stderr, "landwatch: %s: cannot be read or is too large\n", path);
    return whole;
}

static bool accepted(const char *path, landwatch_refusal refusal) {
    if (refusal.fault == LANDWATCH_GOOD) return true;
    (void)fprintf(stderr, "landwatch: %s: line %u: %s\n", path, refusal.line, landwatch_fault_text(refusal.fault));
    return false;
}

static bool read_all(char *const *paths) {
    core_str_t texts[ARGUMENTS - 1];
    for (size_t index = 0; index < ARGUMENTS - 1; index++) {
        if (!load(paths[index], main_texts[index], &texts[index])) return false;
    }
    return accepted(paths[0], landwatch_read_answers(&main_watch, LANDWATCH_HERE, texts[0])) &&
           accepted(paths[1], landwatch_read_answers(&main_watch, LANDWATCH_THERE, texts[1])) &&
           accepted(paths[2], landwatch_read_reasons(&main_watch, texts[2]));
}

int main(int count, char **arguments) {
    landwatch_out out = {stdout, write_file};
    landwatch_sum sum;
    if (count != ARGUMENTS) {
        (void)fputs("usage: landwatch OURS THEIRS REASONS\n", stderr);
        return EXIT_USAGE;
    }
    if (!read_all(arguments + 1)) return EXIT_INPUT;
    sum = landwatch_add_up(&main_watch);
    if (landwatch_write(&main_watch, &sum, &out) && fflush(stdout) == 0) return sum.reached ? 0 : EXIT_NOT_REACHED;
    (void)fputs("landwatch: the output cannot be written\n", stderr);
    return EXIT_OUTPUT;
}
