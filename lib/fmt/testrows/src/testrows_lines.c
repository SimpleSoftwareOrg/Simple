#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/testrows/src/testrows_internal.h"

enum { FINDING_DEPTH = 3, REASON_SIGNS = 2 };

typedef struct said_row {
    const char *word;
    testrows_status status;
    const char *text;
    const char *with_findings;
} said_row;

static const said_row said_rows[] = {
    {"red", TESTROWS_FAIL, "", NULL},
    {"green", TESTROWS_PASS, "", "it said green and has findings"},
    {"nothing", TESTROWS_SKIP, "nothing to judge", "it said nothing and has findings"},
    {"did_not_run", TESTROWS_NOT_RUN, "did not run", NULL},
};

static const said_row said_unknown = {"", TESTROWS_NOT_RUN, "it said an unknown word", NULL};

static bool is_hash(core_str_t text) {
    for (size_t place = 0; place < text.len; place++) {
        char byte = text.ptr[place];
        if (core_parse_hex_nibble(byte) < 0 || core_ascii_lower(byte) != byte) {
            return false;
        }
    }
    return text.len == TESTROWS_HEX;
}

static bool is_name(core_str_t text) {
    return text.len > 0u && text.len <= TESTROWS_NAME_BYTES;
}

static bool in_finding(const testrows_scan *scan) {
    return scan->form == TESTROWS_CHECKS && scan->depth == FINDING_DEPTH;
}

static void finding_end(testrows_scan *scan) {
    core_str_t key = testrows_kept(scan, TESTROWS_WORD_KEY);
    if (!is_hash(key)) {
        scan->line_bad = true;
        return;
    }
    if (scan->findings == 0u) {
        testrows_tell(scan, &scan->told, "", testrows_kept(scan, TESTROWS_WORD_RULE));
        if (testrows_kept(scan, TESTROWS_WORD_FUNCTION).len > 0u) {
            testrows_tell(scan, &scan->told, " in ", testrows_kept(scan, TESTROWS_WORD_FUNCTION));
        }
        testrows_path(scan, testrows_kept(scan, TESTROWS_WORD_FILE), &scan->told.spot);
    }
    if (scan->findings < TESTROWS_KEYS) {
        memcpy(scan->keys + (size_t)scan->findings * TESTROWS_HEX, key.ptr, TESTROWS_HEX);
    }
    scan->findings++;
}

static void line_open(testrows_scan *scan, bool object) {
    scan->line_bad = scan->line_bad || testrows_is_wanted(scan);
    scan->depth++;
    if (object && in_finding(scan)) {
        scan->met &= ~testrows_bits(TESTROWS_WORD_KEY, TESTROWS_WORD_FUNCTION);
    }
}

static void line_close(testrows_scan *scan, bool object) {
    if (object && in_finding(scan)) {
        finding_end(scan);
    }
    scan->depth--;
}

static void line_token(testrows_scan *scan, const jpull_tok_t *token) {
    switch (token->kind) {
    case JP_KEY:
        break;
    case JP_BEGIN_OBJ:
    case JP_BEGIN_ARR:
        line_open(scan, token->kind == JP_BEGIN_OBJ);
        break;
    case JP_END_OBJ:
    case JP_END_ARR:
        line_close(scan, token->kind == JP_END_OBJ);
        break;
    default:
        scan->line_bad = scan->line_bad || (testrows_is_wanted(scan) && !testrows_keep(scan, token));
        break;
    }
    scan->word = token->kind == JP_KEY ? testrows_word_of(token->text) : TESTROWS_WORD_NONE;
}

static void find_reason_place(testrows_scan *scan, core_str_t reason) {
    static const char sign[] = "first: ";
    size_t found = core_str_find(reason, core_str_from_cstr(sign));
    size_t length = sizeof sign - 1u;
    for (uint32_t turn = 0; turn < REASON_SIGNS; turn++) {
        if (found != CORE_NPOS) {
            core_str_t word = testrows_first_word(testrows_behind(reason, found + length));
            word.len -= word.len > 0u && word.ptr[word.len - 1u] == ':' ? 1u : 0u;
            if (testrows_place(scan, word, &scan->told.spot)) {
                return;
            }
        }
        found = testrows_find_last(reason, " at ");
        length = sizeof " at " - 1u;
    }
}

static testrows_status reason_status(core_str_t reason) {
    if (reason.len == 0u) {
        return TESTROWS_PASS;
    }
    if (testrows_starts(reason, "killed by signal") || testrows_starts(reason, "exited ")) {
        return TESTROWS_CRASH;
    }
    return testrows_starts(reason, "timeout after") ? TESTROWS_TIMEOUT : TESTROWS_FAIL;
}

static void read_numbers(testrows_scan *scan) {
    uint64_t total = 0;
    uint64_t passed = 0;
    bool read = core_parse_u64(testrows_kept(scan, TESTROWS_WORD_TOTAL), &total) &&
                core_parse_u64(testrows_kept(scan, TESTROWS_WORD_PASSED), &passed);
    scan->ended = true;
    if (!read || total == 0u || total != scan->tests || passed != scan->passed) {
        testrows_note(scan, TESTROWS_NUMBERS);
    }
}

static bool is_test(const testrows_scan *scan) {
    core_str_t status = testrows_kept(scan, TESTROWS_WORD_STATUS);
    bool has_reason = testrows_kept(scan, TESTROWS_WORD_REASON).len > 0u;
    if (scan->met != testrows_bits(TESTROWS_WORD_ID, TESTROWS_WORD_REASON) || !is_name(testrows_kept(scan, TESTROWS_WORD_ID))) {
        return false;
    }
    return testrows_is(status, has_reason ? "fail" : "pass");
}

static void test_row(testrows_scan *scan, testrows_row *row) {
    core_str_t reason = testrows_kept(scan, TESTROWS_WORD_REASON);
    scan->tests++;
    scan->passed += reason.len == 0u ? 1u : 0u;
    testrows_tell(scan, &scan->told, "", reason);
    find_reason_place(scan, reason);
    testrows_row_begin(scan, row, TESTROWS_IS_TEST, reason_status(reason));
    testrows_row_told(row, &scan->told);
    row->name = testrows_kept(scan, TESTROWS_WORD_ID);
}

static bool test_line(testrows_scan *scan, testrows_row *row) {
    if (scan->ended) {
        testrows_note(scan, TESTROWS_BEHIND);
    }
    if (!scan->line_bad && scan->met == testrows_bits(TESTROWS_WORD_TOTAL, TESTROWS_WORD_PASSED)) {
        read_numbers(scan);
        return false;
    }
    if (scan->line_bad || !is_test(scan)) {
        testrows_note(scan, TESTROWS_BROKEN);
        return false;
    }
    test_row(scan, row);
    return true;
}

static bool is_check(const testrows_scan *scan, uint64_t *milliseconds) {
    uint32_t needed = testrows_bits(TESTROWS_WORD_CHECK, TESTROWS_WORD_TIME);
    if (scan->line_bad || (scan->met & needed) != needed || !is_name(testrows_kept(scan, TESTROWS_WORD_CHECK))) {
        return false;
    }
    return is_hash(testrows_kept(scan, TESTROWS_WORD_VERSION)) && core_parse_u64(testrows_kept(scan, TESTROWS_WORD_TIME), milliseconds);
}

static const said_row *find_said(core_str_t said) {
    for (size_t place = 0; place < sizeof said_rows / sizeof said_rows[0]; place++) {
        if (testrows_is(said, said_rows[place].word)) {
            return &said_rows[place];
        }
    }
    return &said_unknown;
}

static void judge_check(const testrows_scan *scan, testrows_row *row) {
    const said_row *said = find_said(testrows_kept(scan, TESTROWS_WORD_SAID));
    testrows_row_begin(scan, row, TESTROWS_IS_CHECK, said->status);
    row->text = core_str_from_cstr(said->text);
    if (said->status == TESTROWS_FAIL) {
        testrows_row_told(row, &scan->told);
        row->line = 0;
        row->column = 0;
    }
    if (scan->findings > 0u && said->with_findings != NULL) {
        row->status = TESTROWS_NOT_RUN;
        row->text = core_str_from_cstr(said->with_findings);
    }
}

static bool check_line(testrows_scan *scan, testrows_row *row) {
    uint64_t milliseconds = 0;
    if (!is_check(scan, &milliseconds)) {
        testrows_note(scan, TESTROWS_BROKEN);
        return false;
    }
    judge_check(scan, row);
    row->name = testrows_kept(scan, TESTROWS_WORD_CHECK);
    row->version = testrows_kept(scan, TESTROWS_WORD_VERSION);
    row->milliseconds = milliseconds;
    row->has_time = true;
    row->findings = scan->findings;
    row->key_count = scan->findings < TESTROWS_KEYS ? scan->findings : TESTROWS_KEYS;
    row->keys = (core_str_t){scan->keys, (size_t)row->key_count * TESTROWS_HEX};
    return true;
}

bool testrows_line_piece(testrows_scan *scan, core_str_t piece, bool last, testrows_row *row) {
    jpull_tok_t token;
    bool found = false;
    testrows_json_feed(scan, piece, last);
    while (testrows_json_next(scan, &token)) {
        line_token(scan, &token);
    }
    if (!last) {
        return false;
    }
    if (scan->begun) {
        scan->any_line = true;
        found = scan->form == TESTROWS_TESTS ? test_line(scan, row) : check_line(scan, row);
    }
    testrows_json_begin(scan);
    return found;
}

void testrows_lines_end(testrows_scan *scan) {
    if (!scan->any_line) {
        testrows_note(scan, TESTROWS_EMPTY);
    }
    if (scan->form == TESTROWS_TESTS && !scan->ended) {
        testrows_note(scan, TESTROWS_CUT);
    }
}
