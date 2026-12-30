#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "tools/whatships/whatships.h"

enum { EXIT_USAGE = 1, EXIT_INPUT = 2, TEXT_BYTES = 4194304, OUT_BYTES = 2097152 };

static char main_texts[2][TEXT_BYTES];
static whatships_shot main_shots[2];
static whatships_change main_change;
static char main_out[OUT_BYTES];

static bool load(const char *path, char *bytes, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    bool whole;
    if (file == NULL) return false;
    *text = (core_str_t){bytes, fread(bytes, 1, TEXT_BYTES, file)};
    whole = ferror(file) == 0 && text->len < TEXT_BYTES;
    return fclose(file) == 0 && whole;
}

static bool take(const char *path, uint32_t place) {
    core_str_t text;
    uint32_t line;
    if (!load(path, main_texts[place], &text)) {
        (void)fprintf(stderr, "whatships: %s cannot be read or is too large\n", path);
        return false;
    }
    line = whatships_read(text, &main_shots[place]);
    if (line != 0) (void)fprintf(stderr, "whatships: %s: line %u is refused\n", path, line);
    return line == 0;
}

static int show(bool with_memory) {
    const whatships_limits limits = {.rows = whatships_limit_table, .count = whatships_limit_count};
    whatships_walk walk = {.before = &main_shots[0], .after = &main_shots[1]};
    core_buf_t text;
    int answer;
    if (!core_buf_init(&text, main_out, sizeof main_out)) return WHATSHIPS_NOT_WRITTEN;
    answer = whatships_show(&walk, with_memory ? &limits : NULL, &main_change, &text);
    if (answer == WHATSHIPS_NOT_WRITTEN) return answer;
    return fputs(main_out, stdout) != EOF && fflush(stdout) == 0 ? answer : WHATSHIPS_NOT_WRITTEN;
}

int main(int count, char **words) {
    const bool with_memory = count == 4 && strcmp(words[3], "--memory") == 0;
    int result;
    if (count != 3 && !with_memory) {
        (void)fputs("usage: whatships-compare BEFORE AFTER [--memory]\nBEFORE and AFTER are written by whatships.py\n", stderr);
        return EXIT_USAGE;
    }
    if (!take(words[1], 0) || !take(words[2], 1)) return EXIT_INPUT;
    result = show(with_memory);
    if (result == WHATSHIPS_NOT_WRITTEN) (void)fputs("whatships: the output cannot be written\n", stderr);
    if (result == WHATSHIPS_TOO_MUCH) (void)fputs("whatships: too much memory; the sum stands in the memory line\n", stderr);
    return result;
}
