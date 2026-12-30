#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/testrows/src/testrows_internal.h"

enum { ENTRY_DEPTH = 2, FIELD_DEPTH = 3, RANK_MESSAGE = 1, RANK_DETAILS, RANK_SENTENCE };

static uint64_t text_number(core_str_t text) {
    uint64_t number = 0;
    return core_parse_u64(text, &number) ? number : UINT64_MAX;
}

static void target_begin(testrows_scan *scan, core_str_t name) {
    scan->present_length = testrows_store(scan->present, sizeof scan->present, name);
    scan->present_good = false;
    scan->own = false;
    scan->waits_length = 0;
}

static void read_key(testrows_scan *scan, core_str_t key) {
    scan->word = TESTROWS_WORD_NONE;
    if (scan->depth == ENTRY_DEPTH && scan->section == TESTROWS_WORD_RESULTS) {
        target_begin(scan, key);
        return;
    }
    if (scan->depth == ENTRY_DEPTH && scan->section == TESTROWS_WORD_STRINGS) {
        scan->string_id = text_number(key);
        return;
    }
    scan->word = testrows_word_of(key);
    if (scan->depth == 1u) {
        scan->section = scan->word;
    }
}

static core_str_t error_owner(const testrows_scan *scan) {
    core_str_t owner = testrows_kept(scan, TESTROWS_WORD_OWNER);
    core_str_halve(owner, core_str_from_cstr(" ("), &owner, NULL);
    return owner.len > 0u ? owner : (core_str_t){scan->present, scan->present_length};
}

static bool is_held(const testrows_scan *scan, core_str_t owner, core_str_t name) {
    uint64_t message = text_number(testrows_kept(scan, TESTROWS_WORD_MESSAGE));
    for (uint32_t place = 0; place < scan->held_count; place++) {
        const testrows_held *held = &scan->held[place];
        bool same = core_str_eq(owner, (core_str_t){held->target, held->target_length}) &&
                    core_str_eq(name, (core_str_t){held->name, held->name_length});
        if (same && (name.len > 0u || message == held->message)) {
            return true;
        }
    }
    return false;
}

static void hold(testrows_scan *scan, core_str_t owner, core_str_t name) {
    testrows_held *held;
    if (is_held(scan, owner, name)) {
        return;
    }
    if (scan->held_count == TESTROWS_ERRORS || owner.len > TESTROWS_TARGET_BYTES || name.len > TESTROWS_NAME_BYTES) {
        scan->errors_left++;
        return;
    }
    held = &scan->held[scan->held_count];
    scan->held_count++;
    held->target_length = testrows_store(held->target, sizeof held->target, owner);
    held->name_length = testrows_store(held->name, sizeof held->name, name);
    held->message = text_number(testrows_kept(scan, TESTROWS_WORD_MESSAGE));
    held->details = text_number(testrows_kept(scan, TESTROWS_WORD_DETAILS));
}

static void error_end(testrows_scan *scan) {
    core_str_t owner = error_owner(scan);
    core_str_t identifier = testrows_kept(scan, TESTROWS_WORD_IDENTIFIER);
    testrows_untell(&scan->told);
    testrows_tell(scan, &scan->told, "", testrows_kept(scan, TESTROWS_WORD_CATEGORY));
    if (identifier.len > 0u) {
        testrows_tell(scan, &scan->told, " ", identifier);
    }
    if (core_str_eq(owner, (core_str_t){scan->present, scan->present_length})) {
        scan->own = true;
    } else if (scan->waits_length == 0u) {
        scan->waits_length = testrows_store(scan->waits, sizeof scan->waits, owner);
    }
    hold(scan, owner, (core_str_t){scan->told.text, scan->told.text_length});
}

static bool target_end(testrows_scan *scan, testrows_row *row) {
    bool waits = scan->waits_length > 0u && !scan->own;
    scan->tests++;
    scan->passed += scan->present_good ? 1u : 0u;
    testrows_row_begin(scan, row, TESTROWS_IS_TARGET, scan->present_good ? TESTROWS_PASS : TESTROWS_FAIL);
    row->target = (core_str_t){scan->present, scan->present_length};
    if (!scan->present_good && waits) {
        row->status = TESTROWS_NOT_RUN;
        testrows_untell(&scan->told);
        testrows_tell(scan, &scan->told, "", core_str_from_cstr("not built because of"));
        testrows_tell(scan, &scan->told, " ", (core_str_t){scan->waits, scan->waits_length});
        row->text = (core_str_t){scan->told.text, scan->told.text_length};
    }
    return true;
}

static void read_open(testrows_scan *scan, bool object) {
    scan->depth++;
    if (scan->errors_depth > 0u) {
        scan->met &= scan->depth == scan->errors_depth + 1u ? ~testrows_bits(TESTROWS_WORD_MESSAGE, TESTROWS_WORD_OWNER) : UINT32_MAX;
    } else if (object) {
        scan->strings_seen = scan->strings_seen || (scan->depth == ENTRY_DEPTH && scan->word == TESTROWS_WORD_STRINGS);
    } else if (scan->word == TESTROWS_WORD_ERRORS && scan->section == TESTROWS_WORD_RESULTS) {
        scan->errors_depth = scan->depth;
    }
    scan->word = TESTROWS_WORD_NONE;
}

static bool read_close(testrows_scan *scan, bool object, testrows_row *row) {
    scan->depth--;
    scan->word = TESTROWS_WORD_NONE;
    if (scan->errors_depth > 0u) {
        if (object && scan->depth == scan->errors_depth) {
            error_end(scan);
        }
        if (scan->depth < scan->errors_depth) {
            scan->errors_depth = 0;
        }
        return false;
    }
    return object && scan->section == TESTROWS_WORD_RESULTS && scan->depth == ENTRY_DEPTH && target_end(scan, row);
}

static core_str_t first_line(core_str_t text) {
    core_str_t line = {NULL, 0};
    while (text.len > 0u && core_str_trim(line).len == 0u) {
        core_str_t rest = text;
        core_str_halve(rest, core_str_from_cstr("\n"), &line, &text);
    }
    return line;
}

static void take_message(const testrows_scan *scan, testrows_held *held, core_str_t text, uint32_t rank) {
    core_str_t line = first_line(text);
    if (held->rank < rank && core_str_trim(line).len > 0u) {
        testrows_untell(&held->told);
        testrows_tell(scan, &held->told, "", line);
        held->rank = rank;
    }
}

static void take_details(const testrows_scan *scan, testrows_held *held, core_str_t text) {
    core_str_t rest = text;
    while (rest.len > 0u && held->rank < RANK_SENTENCE) {
        core_str_t line;
        core_str_t whole = rest;
        core_str_halve(whole, core_str_from_cstr("\n"), &line, &rest);
        if (testrows_sentence(scan, line, &held->told)) {
            held->rank = RANK_SENTENCE;
        }
    }
    take_message(scan, held, text, RANK_DETAILS);
}

static void read_string(testrows_scan *scan, core_str_t text) {
    if (scan->string_id == UINT64_MAX) {
        return;
    }
    for (uint32_t place = 0; place < scan->held_count; place++) {
        testrows_held *held = &scan->held[place];
        if (held->details == scan->string_id) {
            take_details(scan, held, text);
        }
        if (held->message == scan->string_id) {
            take_message(scan, held, text, RANK_MESSAGE);
        }
    }
}

static void read_top(testrows_scan *scan, jpull_kind_t kind) {
    if (scan->word == TESTROWS_WORD_SUCCESS) {
        scan->said_success = kind == JP_TRUE || kind == JP_FALSE;
        scan->success = kind == JP_TRUE;
    }
    if (scan->word == TESTROWS_WORD_TRUNCATED) {
        scan->said_whole = kind == JP_FALSE;
    }
}

static void read_field(testrows_scan *scan, const jpull_tok_t *token) {
    bool of_error = scan->word >= TESTROWS_WORD_MESSAGE && scan->word <= TESTROWS_WORD_OWNER;
    if (scan->errors_depth > 0u) {
        if (of_error && testrows_can_keep(scan, token)) testrows_keep_text(scan, scan->word, token->text);
        return;
    }
    if (scan->depth == FIELD_DEPTH && scan->word == TESTROWS_WORD_SUCCESS) {
        scan->present_good = token->kind == JP_STRING && testrows_is(token->text, "SUCCESS");
    }
}

static void read_value(testrows_scan *scan, const jpull_tok_t *token) {
    if (scan->depth == 1u) {
        read_top(scan, token->kind);
    } else if (scan->section == TESTROWS_WORD_RESULTS) {
        read_field(scan, token);
    } else if (scan->section == TESTROWS_WORD_STRINGS && scan->depth == ENTRY_DEPTH && token->kind == JP_STRING) {
        read_string(scan, token->text);
    }
    scan->word = TESTROWS_WORD_NONE;
}

static bool read_token(testrows_scan *scan, const jpull_tok_t *token, testrows_row *row) {
    switch (token->kind) {
    case JP_KEY:
        read_key(scan, token->text);
        return false;
    case JP_BEGIN_OBJ:
    case JP_BEGIN_ARR:
        read_open(scan, token->kind == JP_BEGIN_OBJ);
        return false;
    case JP_END_OBJ:
    case JP_END_ARR:
        return read_close(scan, token->kind == JP_END_OBJ, row);
    default:
        read_value(scan, token);
        return false;
    }
}

bool testrows_report_piece(testrows_scan *scan, core_str_t piece, bool last, testrows_row *row) {
    jpull_tok_t token;
    bool found = false;
    testrows_json_feed(scan, piece, last);
    while (testrows_json_next(scan, &token)) {
        found = read_token(scan, &token, row) || found;
    }
    return found;
}

bool testrows_report_held(testrows_scan *scan, testrows_row *row) {
    testrows_held *held;
    if (scan->held_told == scan->held_count) {
        return false;
    }
    held = &scan->held[scan->held_told];
    scan->held_told++;
    if (held->rank == 0u) {
        testrows_tell(scan, &held->told, "", core_str_from_cstr("the report has no text for it"));
    }
    testrows_row_begin(scan, row, TESTROWS_IS_ERROR, TESTROWS_FAIL);
    testrows_row_told(row, &held->told);
    row->target = (core_str_t){held->target, held->target_length};
    row->name = (core_str_t){held->name, held->name_length};
    return true;
}

void testrows_report_end(testrows_scan *scan) {
    if (!scan->begun) {
        testrows_note(scan, TESTROWS_EMPTY);
    }
    if (scan->line_bad || !scan->strings_seen || !scan->said_success || !scan->said_whole) {
        testrows_note(scan, TESTROWS_CUT);
    }
    if (scan->tests == 0u || scan->success != (scan->passed == scan->tests)) {
        testrows_note(scan, TESTROWS_NUMBERS);
    }
}
