#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/lake/usage/lines/usage_lines.h"

enum { WINDOW = 8, STEP = 3 };

static _Alignas(16) unsigned char store[65536];
static simfs_t files;
static ports_kfs_t state;
static usage_lines lines;
static char window[WINDOW];
static char joined[256];

static bool read_by_three(void *context, core_str_t path, usage_piece *piece) {
    const char *text = context;
    size_t length = strlen(text);
    (void)path;
    piece->length = piece->offset < length ? length - (size_t)piece->offset : 0;
    if (piece->length > piece->capacity) piece->length = piece->capacity;
    if (piece->length > STEP) piece->length = STEP;
    memcpy(piece->bytes, text + (piece->length == 0 ? 0 : piece->offset), piece->length);
    return true;
}

static const char *join(void) {
    core_str_t line;
    joined[0] = '\0';
    while (usage_lines_next(&lines, &line)) {
        strncat(joined, line.ptr, line.len);
        strncat(joined, "|", 2);
    }
    return joined;
}

static const char *split(char *text, uint64_t size) {
    memset(&lines, 0, sizeof lines);
    lines.files = (usage_files){read_by_three, text};
    lines.size = size;
    return usage_lines_start(&lines, window, sizeof window) ? join() : "not started";
}

static void check(ctest_t *test, char *text, const char *expected, uint64_t whole) {
    CHECK_EQ_STR(test, split(text, strlen(text)), expected);
    CHECK_EQ_U64(test, lines.whole, whole);
    CHECK(test, !lines.failed);
}

static void t_lines_come_whole_and_in_order(ctest_t *test) {
    static char some[] = "one\n\nthree\nfour567\n";
    static char empty[] = "";
    check(test, some, "one||three|four567|", 19);
    CHECK_EQ_U64(test, lines.too_long, 0);
    check(test, empty, "", 0);
}

static void t_an_unfinished_line_is_not_given(ctest_t *test) {
    static char some[] = "one\ntwo";
    static char only[] = "two";
    static char wide[] = "one\n0123456789";
    check(test, some, "one|", 4);
    check(test, only, "", 0);
    check(test, wide, "one|", 4);
    CHECK_EQ_U64(test, lines.too_long, 0);
}

static void t_a_line_that_does_not_fit_with_its_end_is_skipped(ctest_t *test) {
    static char some[] = "1234567\n12345678\n0123456789012345678901234\nlast\n";
    check(test, some, "1234567|last|", 48);
    CHECK_EQ_U64(test, lines.too_long, 2);
}

static void t_reading_stops_at_the_given_size(ctest_t *test) {
    static char some[] = "one\ntwo\nthree\n";
    CHECK_EQ_STR(test, split(some, 8), "one|two|");
    CHECK_EQ_STR(test, split(some, 7), "one|");
    CHECK_EQ_U64(test, lines.whole, 4);
}

static void t_reading_begins_at_the_given_place(ctest_t *test) {
    static char some[] = "one\ntwo\nthree\nfo";
    memset(&lines, 0, sizeof lines);
    lines.files = (usage_files){read_by_three, some};
    lines.size = strlen(some);
    lines.from = 4;
    CHECK(test, usage_lines_start(&lines, window, sizeof window));
    CHECK_EQ_STR(test, join(), "two|three|");
    CHECK_EQ_U64(test, lines.whole, 14);
    lines.from = lines.size;
    CHECK(test, usage_lines_start(&lines, window, sizeof window));
    CHECK_EQ_STR(test, join(), "");
    CHECK_EQ_U64(test, lines.whole, lines.size);
    lines.from = lines.size + 1;
    CHECK(test, !usage_lines_start(&lines, window, sizeof window));
}

static void t_a_file_shorter_than_its_size_is_told(ctest_t *test) {
    static char some[] = "one\ntwo\n";
    CHECK_EQ_STR(test, split(some, 9), "one|two|");
    CHECK(test, lines.failed);
}

static void t_a_table_of_the_state_folder_is_read(ctest_t *test) {
    static const core_str_t name = {"table", 5};
    static const core_str_t other = {"other", 5};
    CHECK(test, simfs_init(&files, (simfs_storage){store, sizeof store}, 2, 1024));
    state = simfs_port(&files);
    CHECK_EQ_U64(test, simfs_append_sync(&files, name, "one\ntwo\n", 8), PORTS_KFS_OK);
    memset(&lines, 0, sizeof lines);
    lines.files = usage_files_of(&state);
    lines.path = name;
    CHECK(test, usage_file_size(&state, name, &lines.size));
    CHECK_EQ_U64(test, lines.size, 8);
    CHECK(test, usage_lines_start(&lines, window, sizeof window));
    CHECK_EQ_STR(test, join(), "one|two|");
    CHECK(test, usage_file_size(&state, other, &lines.size));
    CHECK_EQ_U64(test, lines.size, 0);
    CHECK(test, !usage_file_size(&state, (core_str_t){"a/b", 3}, &lines.size));
}

static void t_a_reader_without_memory_does_not_start(ctest_t *test) {
    memset(&lines, 0, sizeof lines);
    CHECK(test, !usage_lines_start(&lines, window, sizeof window));
    lines.files = (usage_files){read_by_three, joined};
    CHECK(test, !usage_lines_start(&lines, NULL, sizeof window));
    CHECK(test, !usage_lines_start(&lines, window, 0));
}

CTEST_SUITE("usage_lines", {"lines_come_whole_and_in_order", t_lines_come_whole_and_in_order},
            {"an_unfinished_line_is_not_given", t_an_unfinished_line_is_not_given},
            {"a_line_that_does_not_fit_with_its_end_is_skipped", t_a_line_that_does_not_fit_with_its_end_is_skipped},
            {"reading_stops_at_the_given_size", t_reading_stops_at_the_given_size},
            {"reading_begins_at_the_given_place", t_reading_begins_at_the_given_place},
            {"a_file_shorter_than_its_size_is_told", t_a_file_shorter_than_its_size_is_told},
            {"a_table_of_the_state_folder_is_read", t_a_table_of_the_state_folder_is_read},
            {"a_reader_without_memory_does_not_start", t_a_reader_without_memory_does_not_start})
