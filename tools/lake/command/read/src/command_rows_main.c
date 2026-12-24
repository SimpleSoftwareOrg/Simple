#include <stdio.h>
#include <string.h>

#include "tools/lake/command/read/command_read.h"

enum { COMMAND_EXIT_USAGE = 1, COMMAND_EXIT_INPUT = 2, COMMAND_EXIT_OUTPUT = 6 };

static command_rows rows_now;
static core_str_t pass_words[COMMAND_PASS_WORDS];
static char read_bytes[COMMAND_TEXT_BYTES];

static bool write_out(void *context, const char *text, size_t length) {
    (void)context;
    return fwrite(text, 1, length, stdout) == length;
}

static bool read_pass(int count, char **arguments, command_words *pass) {
    int index;
    for (index = 1; index < count; index += 2) {
        if (strcmp(arguments[index], "--pass") != 0 || index + 1 == count || pass->count == COMMAND_PASS_WORDS) return false;
        pass_words[pass->count] = core_str_from_cstr(arguments[index + 1]);
        if (!command_word_ok(pass_words[pass->count])) return false;
        pass->count++;
    }
    return true;
}

static bool write_all(void) {
    core_str_t bytes = {read_bytes, 0};
    do {
        bytes.len = fread(read_bytes, 1, sizeof read_bytes, stdin);
        if (!command_rows_feed(&rows_now, bytes)) return false;
    } while (bytes.len == sizeof read_bytes);
    return command_rows_end(&rows_now) && fflush(stdout) == 0;
}

static bool write_counts(const command_counts *counts) {
    return fprintf(stderr, "lines %llu rows %llu malformed %llu too-long %llu without-digest %llu\n", (unsigned long long)counts->lines,
                   (unsigned long long)counts->rows, (unsigned long long)counts->malformed, (unsigned long long)counts->too_long,
                   (unsigned long long)counts->without_digest) > 0;
}

int main(int count, char **arguments) {
    command_words pass = {pass_words, 0};
    if (!read_pass(count, arguments, &pass)) {
        (void)fputs("usage: command-rows [--pass NAME]... < transcript lines (at most 16 names)\n", stderr);
        return COMMAND_EXIT_USAGE;
    }
    command_rows_start(&rows_now, &pass, write_out, NULL);
    if (!write_all()) {
        (void)fputs("command-rows: the output cannot be written\n", stderr);
        return COMMAND_EXIT_OUTPUT;
    }
    if (ferror(stdin) != 0) {
        (void)fputs("command-rows: the input cannot be read\n", stderr);
        return COMMAND_EXIT_INPUT;
    }
    return write_counts(&rows_now.reading.counts) ? 0 : COMMAND_EXIT_OUTPUT;
}
