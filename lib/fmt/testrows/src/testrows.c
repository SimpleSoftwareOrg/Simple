#include "lib/fmt/testrows/testrows.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/testrows/src/testrows_internal.h"

static const char *const trouble_texts[] = {
    "",
    "the file is empty",
    "a line cannot be read",
    "the file ends too early",
    "the numbers at the end do not fit",
    "there is something behind the end",
    "the two files do not say the same",
};

static const char *const status_words[] = {"", "pass", "fail", "crash", "timeout", "skip", "not_run", "left_out"};

core_str_t testrows_status_word(testrows_status status) {
    bool known = status >= TESTROWS_PASS && status <= TESTROWS_LEFT_OUT;
    return core_str_from_cstr(known ? status_words[status] : "");
}

void testrows_note(testrows_scan *scan, testrows_trouble trouble) {
    if (scan->trouble == TESTROWS_FINE) {
        scan->trouble = trouble;
    }
}

void testrows_row_begin(const testrows_scan *scan, testrows_row *row, testrows_what what, testrows_status status) {
    memset(row, 0, sizeof *row);
    row->what = what;
    row->status = status;
    row->target = (core_str_t){scan->target, scan->target_length};
}

void testrows_row_told(testrows_row *row, const testrows_told *told) {
    row->text = (core_str_t){told->text, told->text_length};
    row->file = (core_str_t){told->spot.file, told->spot.file_length};
    row->line = told->spot.line;
    row->column = told->spot.column;
}

bool testrows_begin(testrows_scan *scan, testrows_form form, testrows_given given) {
    if (scan == NULL) {
        return false;
    }
    memset(scan, 0, sizeof *scan);
    if (form < TESTROWS_TESTS || form > TESTROWS_COMPILER || given.target.len > TESTROWS_TARGET_BYTES || given.root.len > TESTROWS_ROOT_BYTES) {
        return false;
    }
    while (given.root.len > 0u && given.root.ptr[given.root.len - 1u] == '/') {
        given.root.len--;
    }
    scan->form = form;
    scan->target_length = testrows_store(scan->target, sizeof scan->target, given.target);
    scan->root_length = testrows_store(scan->root, sizeof scan->root, given.root);
    testrows_json_begin(scan);
    return true;
}

static core_str_t take_piece(const testrows_scan *scan, core_str_t *rest, bool *last) {
    core_str_t piece = *rest;
    core_str_t after = {NULL, 0};
    size_t found;
    if (scan->form != TESTROWS_REPORT) {
        *last = core_str_split_once(*rest, core_str_from_cstr("\n"), &piece, &after);
        *rest = after;
        return piece;
    }
    found = core_str_find(*rest, core_str_from_cstr("}"));
    piece.len = found == CORE_NPOS ? rest->len : found + 1u;
    *last = false;
    *rest = (core_str_t){rest->ptr + piece.len, rest->len - piece.len};
    return piece;
}

static bool take_text(testrows_scan *scan, core_str_t piece, bool last, testrows_row *row) {
    core_str_t line;
    scan->room_used += testrows_store(scan->room + scan->room_used, sizeof scan->room - scan->room_used, piece);
    if (!last) {
        return false;
    }
    line = (core_str_t){scan->room, scan->room_used};
    scan->room_used = 0;
    if (scan->form == TESTROWS_COMPILER) {
        return testrows_compiler_line(scan, line, row);
    }
    testrows_fuzz_line(scan, line);
    return false;
}

static bool take(testrows_scan *scan, core_str_t piece, bool last, testrows_row *row) {
    switch (scan->form) {
    case TESTROWS_TESTS:
    case TESTROWS_CHECKS:
        return testrows_line_piece(scan, piece, last, row);
    case TESTROWS_REPORT:
        return testrows_report_piece(scan, piece, last, row);
    default:
        return take_text(scan, piece, last, row);
    }
}

bool testrows_feed(testrows_scan *scan, core_str_t *rest, testrows_row *row) {
    bool found = false;
    if (scan == NULL || rest == NULL || row == NULL || scan->form == 0 || scan->flushed) {
        return false;
    }
    while (!found && rest->len > 0u) {
        bool last = false;
        core_str_t piece = take_piece(scan, rest, &last);
        found = take(scan, piece, last, row);
    }
    return found;
}

static bool take_last(testrows_scan *scan, testrows_row *row) {
    core_str_t nothing = {NULL, 0};
    bool is_text = scan->form == TESTROWS_FUZZ || scan->form == TESTROWS_COMPILER;
    bool found = (!is_text || scan->room_used > 0u) && take(scan, nothing, true, row);
    scan->flushed = true;
    switch (scan->form) {
    case TESTROWS_COMPILER:
        return found;
    case TESTROWS_FUZZ:
        return testrows_fuzz_end(scan, row);
    case TESTROWS_REPORT:
        testrows_report_end(scan);
        return found;
    default:
        testrows_lines_end(scan);
        return found;
    }
}

bool testrows_finish(testrows_scan *scan, testrows_row *row) {
    if (scan == NULL || row == NULL || scan->form == 0) {
        return false;
    }
    if ((!scan->flushed && take_last(scan, row)) || testrows_report_held(scan, row)) {
        return true;
    }
    if (scan->trouble == TESTROWS_FINE || scan->told_end) {
        return false;
    }
    scan->told_end = true;
    testrows_row_begin(scan, row, TESTROWS_IS_END, TESTROWS_NOT_RUN);
    row->text = core_str_from_cstr(trouble_texts[scan->trouble]);
    return true;
}
