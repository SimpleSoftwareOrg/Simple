#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/shfind/tests/shfind_kit.h"

enum { WORDS = 10, HEAD = 3, RAW = 215, RAW_MOST = 8, LEAST_BUDGET = 16, WAYS = 3, PATTERN = 256 };

enum { FOLD = 1, WORD = 2, LINE = 4, INVERT = 8, FIXED = 16, EXTENDED = 32 };

static const char *const g_vocabulary[] = {"-n", "-i", "-l", "-L", "-c", "-r", "-R", "-E", "-F", "-w", "-x", "-v", "-o", "-h", "-H", "-q", "-s",
    "-m", "-A", "-B", "-C", "-e", "-g", "-t", "--files", "--", "-", "1", "2", "-A1", "-C2", "-m1", "-rn", "count", "int", "one|int", "one\\|int",
    "c.*t", "[a-z]*", "^int", "\\w+", "x*", "", "co*unt", "main.c", "lib", "lib/", ".", "bytes", "lost", "nope", "way", "odd/latin", "odd/signs",
    "empty", "no_end", "lines", "/tree", "..", "*.c", "!*.c", "c", "md", "--include", "--exclude", "--exclude-dir", "--include=*.c", "[!a-l]*",
    "**/er/**", "*.{c,h}"};

static const char *const g_ways[] = {"a", "ab", "abc", "b", "aab", "a*b", "ab*", "a.c", "a\\+b", "a+b", "(ab)*c", "\\(ab\\)*c", "[ab]c", "[^a]b",
    "^a", "c$", "abca", "ba*c", "a\\?b", "ab?c", "a{2}b", "a\\{2\\}b", "(a|bc)a", "a\\.b", ".", "ab|ca", "ab\\|ca", "^$", "", "cab", "a|b", "bbbb",
    "ab+*", "abc{0,2}", "c\\{0,1\\}ab", "ca{", "A", "aBc", "(b)(c)+", "[[:upper:]]a", "\\bab", "b\\>", "a**b"};

static shfind_kit_said g_whole;
static shfind_kit_said g_pieces;
static linematch_program g_program;
static linematch_memory g_memory;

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
    require(g_whole.answer == SHFIND_DONE || g_whole.answer == SHFIND_NOT_OURS);
    require(g_whole.answer == g_pieces.answer);
    if (g_whole.answer == SHFIND_NOT_OURS) return;
    require(g_whole.exit_code == g_pieces.exit_code);
    require(g_whole.output_length == g_pieces.output_length && g_whole.errors_length == g_pieces.errors_length);
    require(memcmp(g_whole.output, g_pieces.output, g_whole.output_length) == 0);
    require(memcmp(g_whole.errors, g_pieces.errors, g_whole.errors_length) == 0);
}

static void ask_both(const shfind_call *call, uint8_t seed) {
    shfind_kit_call(call, SHFIND_KIT_WHOLE, SHFIND_KIT_ROOM, &g_whole);
    shfind_kit_call(call, LEAST_BUDGET + seed, 1u + seed % RAW_MOST, &g_pieces);
    compare();
}

static void ask_any_line(const uint8_t *data, size_t size) {
    static core_str_t words[WORDS];
    shfind_call call = {0};
    size_t place = HEAD;
    shfind_kit_split(data[0] % 4u == 0 ? "grep" : "rg", words, &call);
    call.input = (core_str_t){(const char *)data, size};
    call.has_input = data[1] >= RAW;
    while (place < size && call.count < WORDS) {
        place += read_word(data + place, size - place, &words[call.count]);
        call.count++;
    }
    ask_both(&call, data[1]);
}

static uint64_t count_slowly(core_str_t text, bool inverted) {
    uint64_t count = 0;
    core_str_t feed = core_str_from_cstr("\n");
    while (text.len != 0) {
        core_str_t line = {0};
        (void)core_str_split_once(text, feed, &line, &text);
        count += linematch_find(&g_program, (linematch_line){line, 0}, &g_memory) != inverted;
    }
    return count;
}

static uint64_t number_said(void) {
    uint64_t number = 0;
    for (size_t index = 0; index + 1u < g_whole.output_length; index++) number = number * 10u + (uint64_t)(g_whole.output[index] - '0');
    return number;
}

static core_str_t join_ways(const uint8_t *data, char *pattern) {
    size_t length = 0;
    for (size_t index = 0; index <= data[1] % WAYS; index++) {
        core_str_t way = core_str_from_cstr(g_ways[(data[2] + index * data[0]) % (sizeof g_ways / sizeof g_ways[0])]);
        if (index != 0) pattern[length++] = '\n';
        if (way.len != 0) memcpy(pattern + length, way.ptr, way.len);
        length += way.len;
    }
    return (core_str_t){pattern, length};
}

static size_t add_flags(uint8_t bits, core_str_t *words) {
    static const char *const names[] = {"-i", "-w", "-x", "-v"};
    size_t count = 0;
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if ((bits >> index & 1u) != 0) words[count++] = core_str_from_cstr(names[index]);
    }
    if ((bits & FIXED) != 0) {
        words[count++] = core_str_from_cstr("-F");
    } else if ((bits & EXTENDED) != 0) {
        words[count++] = core_str_from_cstr("-E");
    }
    return count;
}

static void compare_with_every_line(const uint8_t *data, size_t size) {
    static char pattern[PATTERN];
    static core_str_t words[WORDS];
    shfind_call call = {0};
    uint8_t bits = data[0];
    linematch_spelling spelling = (bits & EXTENDED) != 0 ? LINEMATCH_EXTENDED : LINEMATCH_BASIC;
    linematch_options options = {(bits & FIXED) != 0 ? LINEMATCH_FIXED : spelling, (bits & FOLD) != 0, (bits & WORD) != 0, (bits & LINE) != 0};
    shfind_kit_split("grep~-c", words, &call);
    call.count += add_flags(bits, words + call.count);
    words[call.count] = core_str_from_cstr("-e");
    words[call.count + 1u] = join_ways(data, pattern);
    call.count += 2u;
    call.input = (core_str_t){(const char *)data + HEAD, size - HEAD};
    call.has_input = true;
    ask_both(&call, data[1]);
    if (g_whole.answer != SHFIND_DONE || memchr(data + HEAD, '\0', size - HEAD) != NULL || g_whole.output_length == 0) return;
    require(linematch_compile(words[call.count - 1u], &options, &g_program) == LINEMATCH_GOOD);
    require(number_said() == count_slowly(call.input, (bits & INVERT) != 0));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size <= HEAD) return 0;
    require(shfind_kit_open());
    if (data[0] % 2u == 0) {
        ask_any_line(data, size);
    } else {
        compare_with_every_line(data + 1, size - 1);
    }
    return 0;
}
