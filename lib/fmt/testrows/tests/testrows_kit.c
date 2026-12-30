#include "lib/fmt/testrows/tests/testrows_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/testrows/checks.h"
#include "lib/fmt/testrows/compiler_header.h"
#include "lib/fmt/testrows/compiler_link.h"
#include "lib/fmt/testrows/compiler_macro.h"
#include "lib/fmt/testrows/compiler_plain.h"
#include "lib/fmt/testrows/fuzz_green.h"
#include "lib/fmt/testrows/fuzz_overflow.h"
#include "lib/fmt/testrows/fuzz_red.h"
#include "lib/fmt/testrows/report_green.h"
#include "lib/fmt/testrows/report_red.h"
#include "lib/fmt/testrows/rows.h"
#include "lib/fmt/testrows/tests_green.h"
#include "lib/fmt/testrows/tests_red.h"

enum { VERSION_SHOWN = 4 };

typedef struct embedded {
    const char *name;
    testrows_form form;
    const unsigned char *bytes;
    const size_t *length;
} embedded;

static const embedded files[TESTROWS_KIT_FILES] = {
    {"tests_green.jsonl", TESTROWS_TESTS, testrows_tests_green, &testrows_tests_green_len},
    {"tests_red.jsonl", TESTROWS_TESTS, testrows_tests_red, &testrows_tests_red_len},
    {"fuzz_green.txt", TESTROWS_FUZZ, testrows_fuzz_green, &testrows_fuzz_green_len},
    {"fuzz_red.txt", TESTROWS_FUZZ, testrows_fuzz_red, &testrows_fuzz_red_len},
    {"fuzz_overflow.txt", TESTROWS_FUZZ, testrows_fuzz_overflow, &testrows_fuzz_overflow_len},
    {"report_green.json", TESTROWS_REPORT, testrows_report_green, &testrows_report_green_len},
    {"report_red.json", TESTROWS_REPORT, testrows_report_red, &testrows_report_red_len},
    {"checks.jsonl", TESTROWS_CHECKS, testrows_checks, &testrows_checks_len},
    {"compiler_plain.txt", TESTROWS_COMPILER, testrows_compiler_plain, &testrows_compiler_plain_len},
    {"compiler_macro.txt", TESTROWS_COMPILER, testrows_compiler_macro, &testrows_compiler_macro_len},
    {"compiler_header.txt", TESTROWS_COMPILER, testrows_compiler_header, &testrows_compiler_header_len},
    {"compiler_link.txt", TESTROWS_COMPILER, testrows_compiler_link, &testrows_compiler_link_len},
};

static testrows_scan kit_scan;
static char kit_room[TESTROWS_KIT_WHOLE];

testrows_kit_file testrows_kit_file_at(size_t number) {
    const embedded *file = &files[number];
    return (testrows_kit_file){file->name, file->form, {(const char *)file->bytes, *file->length}};
}

core_str_t testrows_kit_wanted(void) {
    return (core_str_t){(const char *)testrows_rows, testrows_rows_len};
}

testrows_given testrows_kit_given(void) {
    return (testrows_given){core_str_from_cstr(TESTROWS_KIT_TARGET), core_str_from_cstr(TESTROWS_KIT_ROOT)};
}

uint64_t testrows_kit_left(void) {
    return kit_scan.errors_left;
}

static void put_text(core_buf_t *into, core_str_t text) {
    if (text.len == 0u) {
        core_buf_put_char(into, '-');
    }
    for (size_t place = 0; place < text.len; place++) {
        core_str_t byte = {text.ptr + place, 1};
        core_buf_put_str(into, core_str_eq(byte, core_str_from_cstr("\n")) ? core_str_from_cstr("/") : byte);
    }
}

static void put_number(core_buf_t *into, const char *before, uint64_t number) {
    core_buf_put_str(into, core_str_from_cstr(before));
    core_buf_put_u64(into, number);
}

static void put_check(core_buf_t *into, const testrows_row *row) {
    core_buf_put_char(into, ' ');
    core_buf_put_str(into, (core_str_t){row->version.ptr, VERSION_SHOWN});
    put_number(into, " ", row->milliseconds);
    put_number(into, "ms ", row->findings);
    put_number(into, " findings ", row->keys.len / TESTROWS_HEX);
    core_buf_put_str(into, core_str_from_cstr(" keys"));
}

static void put_row(core_buf_t *into, const testrows_row *row) {
    static const char *const kinds[] = {"none", "test ", "target ", "error ", "check ", "end "};
    core_buf_put_str(into, core_str_from_cstr(kinds[row->what]));
    core_buf_put_str(into, testrows_status_word(row->status));
    core_buf_put_char(into, ' ');
    put_text(into, row->target);
    core_buf_put_char(into, ' ');
    put_text(into, row->name);
    core_buf_put_char(into, ' ');
    put_text(into, row->file);
    put_number(into, ":", row->line);
    put_number(into, ":", row->column);
    if (row->has_time) {
        put_check(into, row);
    }
    core_buf_put_str(into, core_str_from_cstr(" | "));
    put_text(into, row->text);
    core_buf_put_char(into, '\n');
}

static void feed_piece(core_buf_t *into, core_str_t piece) {
    static char copy[TESTROWS_KIT_PIECE];
    core_str_t rest = piece;
    testrows_row row;
    if (piece.len <= sizeof copy) {
        memcpy(copy, piece.ptr, piece.len);
        rest.ptr = copy;
    }
    while (testrows_feed(&kit_scan, &rest, &row)) {
        put_row(into, &row);
    }
    memset(copy, 0x5A, sizeof copy);
}

void testrows_kit_put(core_buf_t *into, testrows_form form, core_str_t text, size_t piece) {
    testrows_row row;
    if (!testrows_begin(&kit_scan, form, testrows_kit_given())) {
        abort();
    }
    while (text.len > 0u) {
        size_t length = text.len < piece ? text.len : piece;
        feed_piece(into, (core_str_t){text.ptr, length});
        text = (core_str_t){text.ptr + length, text.len - length};
    }
    while (testrows_finish(&kit_scan, &row)) {
        put_row(into, &row);
    }
    if (core_buf_overflow(into)) {
        abort();
    }
}

const char *testrows_kit_rows(testrows_form form, core_str_t text, size_t piece) {
    core_buf_t into;
    if (!core_buf_init(&into, kit_room, sizeof kit_room)) {
        abort();
    }
    testrows_kit_put(&into, form, text, piece);
    return core_buf_cstr(&into);
}
