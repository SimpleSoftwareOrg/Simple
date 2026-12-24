#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "tools/lake/command/kind/command_kind.h"

enum { COMMAND_EXIT_USAGE = 1, COMMAND_EXIT_INPUT = 2, COMMAND_EXIT_OUTPUT = 6 };

static command_kinds kinds_now;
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
        if (!command_kinds_feed(&kinds_now, bytes)) return false;
    } while (bytes.len == sizeof read_bytes);
    return command_kinds_end(&kinds_now) && fflush(stdout) == 0;
}

int main(int count, char **arguments) {
    command_words pass = {pass_words, 0};
    if (!read_pass(count, arguments, &pass)) {
        (void)fputs("usage: command-kind [--pass NAME]... < one command text per line (at most 16 names)\n", stderr);
        return COMMAND_EXIT_USAGE;
    }
    command_kinds_start(&kinds_now, &pass, write_out, NULL);
    if (!write_all()) {
        (void)fputs("command-kind: the output cannot be written\n", stderr);
        return COMMAND_EXIT_OUTPUT;
    }
    if (ferror(stdin) != 0) {
        (void)fputs("command-kind: the input cannot be read\n", stderr);
        return COMMAND_EXIT_INPUT;
    }
    return 0;
}
