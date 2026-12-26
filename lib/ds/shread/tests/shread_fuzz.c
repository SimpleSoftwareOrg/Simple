#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/shread/tests/shread_kit.h"

enum { WORDS = 10, HEAD = 2, RAW = 200, RAW_MOST = 8, WHOLE = 1 << 20, LEAST_BUDGET = 16 };

static const char *const g_commands[] = {"ls",      "cat",  "head",   "tail", "wc",    "nl",   "find", "stat", "pwd", "basename",
                                         "dirname", "echo", "printf", "true", "false", "test", "["};

static const char *const g_vocabulary[] = {
    "-l",     "-a",     "-R",       "-d",         "-1",     "-la",  "-n",     "-c",      "-w",     "-ba",   "-b",    "-5",    "+3",      "3",
    "0",      "-2",     "--",       "-",          "a",      "t",    "f",      "l",       "-name",  "-iname", "-path", "-type", "-maxdepth", "-not",
    "-print", "-o",     "!",        "*",          "*.c",    "[a-l]*", "?*.?", "*deep*",  "a.txt",  "lib",   "lib/",  ".",     "./lib/deep", "way",
    "way/",   "lost",   "again",    "nope",       "a.txt/", "no_end", "empty", "blank",  "bytes",  "lib/..", "/tree", "/tree/lib-a", "..",   "%s",
    "%n",     "%s\\n",  "%d",       "%%",         "%s %n",  "]",    "=",      "!=",      "-eq",    "-lt",   "-e",    "-f",    "-s",      "-x",
    "-L",     "",       ".c",
};

static shread_kit_said g_whole;
static shread_kit_said g_pieces;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static size_t read_word(const uint8_t *data, size_t size, core_str_t *word) {
    if (data[0] < RAW) {
        *word = core_str_from_cstr(g_vocabulary[data[0] % (sizeof g_vocabulary / sizeof g_vocabulary[0])]);
        return 1;
    }
    size_t length = data[0] % RAW_MOST;
    if (length > size - 1u) length = size - 1u;
    *word = (core_str_t){(const char *)data + 1, length};
    return length + 1u;
}

static void compare(void) {
    require(!g_whole.over && !g_pieces.over);
    require(g_whole.answer == SHREAD_DONE || g_whole.answer == SHREAD_NOT_OURS);
    require(g_whole.answer == g_pieces.answer);
    if (g_whole.answer == SHREAD_NOT_OURS) return;
    require(g_whole.exit_code == g_pieces.exit_code);
    require(g_whole.output_length == g_pieces.output_length && g_whole.errors_length == g_pieces.errors_length);
    require(memcmp(g_whole.output, g_pieces.output, g_whole.output_length) == 0);
    require(memcmp(g_whole.errors, g_pieces.errors, g_whole.errors_length) == 0);
    require(g_whole.errors_length == 0 || g_whole.exit_code != 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t words[WORDS];
    shread_call call = {.words = words, .place = {"/tree", 5}, .tree = shread_kit_port()};
    size_t place = HEAD;
    if (size < HEAD) return 0;
    call.input = (core_str_t){(const char *)data, size};
    call.input_is_file = data[1] >= RAW;
    words[0] = core_str_from_cstr(g_commands[data[0] % (sizeof g_commands / sizeof g_commands[0])]);
    call.count = 1;
    while (place < size && call.count < WORDS) {
        place += read_word(data + place, size - place, &words[call.count]);
        call.count++;
    }
    require(shread_kit_open());
    shread_kit_call(&call, WHOLE, SHREAD_KIT_ROOM, &g_whole);
    shread_kit_call(&call, LEAST_BUDGET + data[1], 1u + data[1] % RAW_MOST, &g_pieces);
    compare();
    return 0;
}
