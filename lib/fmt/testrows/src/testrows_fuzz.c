#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/testrows/src/testrows_internal.h"

enum { FRAMES = 3, VERDICT_LINES = 2 };

static void read_verdict(testrows_scan *scan, core_str_t line) {
    core_str_t verdict = {scan->present, scan->present_length};
    core_str_t said;
    if (scan->line_count == 0u) {
        scan->present_length = testrows_store(scan->present, sizeof scan->present, line);
        scan->present_good = testrows_is(line, "pass");
        return;
    }
    scan->is_same = testrows_starts(line, "fuzz: ") && core_str_split_once(line, core_str_from_cstr(" verdict: "), NULL, &said) &&
                    core_str_eq(said, verdict);
}

static void read_reproducer(testrows_scan *scan, core_str_t line) {
    core_str_t name = testrows_first_word(testrows_behind(line, sizeof "reproducer: " - 1u));
    name.len = name.len > TESTROWS_NAME_BYTES ? TESTROWS_NAME_BYTES : name.len;
    if (testrows_kept(scan, TESTROWS_WORD_ID).len == 0u) {
        testrows_keep_text(scan, TESTROWS_WORD_ID, name);
    }
}

static bool read_error(testrows_scan *scan, core_str_t line) {
    core_str_t message;
    bool found = core_str_split_once(line, core_str_from_cstr("ERROR: "), NULL, &message) ||
                 core_str_split_once(line, core_str_from_cstr("runtime error: "), NULL, &message);
    scan->findings += found ? 1u : 0u;
    if (found && scan->told.text_length == 0u) {
        testrows_tell(scan, &scan->told, "", message);
    }
    return found;
}

static void read_frame(testrows_scan *scan, core_str_t line) {
    core_str_t frame = core_str_trim(line);
    core_str_t called;
    size_t blank;
    if (scan->frames == FRAMES || !testrows_starts(frame, "#") || !core_str_split_once(frame, core_str_from_cstr(" in "), NULL, &called)) {
        return;
    }
    scan->frames++;
    testrows_tell(scan, &scan->told, "\n", called);
    if (scan->told.spot.line == 0u) {
        blank = testrows_find_last(called, " ");
        (void)testrows_place(scan, blank == CORE_NPOS ? called : testrows_behind(called, blank + 1u), &scan->told.spot);
    }
}

void testrows_fuzz_line(testrows_scan *scan, core_str_t line) {
    if (scan->line_count < VERDICT_LINES) {
        read_verdict(scan, line);
    } else if (testrows_starts(line, "reproducer: ")) {
        read_reproducer(scan, line);
    } else if (!read_error(scan, line)) {
        read_frame(scan, line);
    }
    scan->line_count++;
}

static testrows_status name_status(core_str_t name) {
    if (testrows_starts(name, "crash-") || testrows_starts(name, "oom-")) {
        return TESTROWS_CRASH;
    }
    return testrows_starts(name, "timeout-") ? TESTROWS_TIMEOUT : TESTROWS_FAIL;
}

bool testrows_fuzz_end(testrows_scan *scan, testrows_row *row) {
    core_str_t verdict = {scan->present, scan->present_length};
    core_str_t name = testrows_kept(scan, TESTROWS_WORD_ID);
    if (scan->present_good && scan->is_same && name.len == 0u && scan->findings == 0u) {
        testrows_row_begin(scan, row, TESTROWS_IS_TEST, TESTROWS_PASS);
        return true;
    }
    if (!testrows_starts(verdict, "fail ")) {
        testrows_note(scan, scan->line_count == 0u ? TESTROWS_EMPTY : TESTROWS_TWO_WORDS);
        return false;
    }
    if (scan->told.text_length == 0u) {
        testrows_tell(scan, &scan->told, "", verdict);
    }
    testrows_row_begin(scan, row, TESTROWS_IS_TEST, name_status(name));
    testrows_row_told(row, &scan->told);
    row->name = name;
    return true;
}
