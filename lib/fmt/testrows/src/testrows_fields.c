#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/testrows/src/testrows_internal.h"

typedef struct word_row {
    const char *text;
    uint32_t tests_depth;
    uint32_t checks_depth;
} word_row;

static const word_row words[TESTROWS_WORDS] = {
    [TESTROWS_WORD_NONE] = {"", 0, 0},
    [TESTROWS_WORD_ID] = {"id", 1, 0},
    [TESTROWS_WORD_STATUS] = {"status", 1, 0},
    [TESTROWS_WORD_REASON] = {"reason", 1, 0},
    [TESTROWS_WORD_TOTAL] = {"total", 2, 0},
    [TESTROWS_WORD_PASSED] = {"passed", 2, 0},
    [TESTROWS_WORD_CHECK] = {"check", 0, 1},
    [TESTROWS_WORD_VERSION] = {"version", 0, 1},
    [TESTROWS_WORD_SAID] = {"said", 0, 1},
    [TESTROWS_WORD_TIME] = {"ms", 0, 1},
    [TESTROWS_WORD_KEY] = {"key", 0, 3},
    [TESTROWS_WORD_RULE] = {"rule", 0, 3},
    [TESTROWS_WORD_FILE] = {"file", 0, 3},
    [TESTROWS_WORD_FUNCTION] = {"function", 0, 3},
    [TESTROWS_WORD_SUCCESS] = {"success", 0, 0},
    [TESTROWS_WORD_TRUNCATED] = {"truncated", 0, 0},
    [TESTROWS_WORD_MESSAGE] = {"message_content", 0, 0},
    [TESTROWS_WORD_DETAILS] = {"stderr_content", 0, 0},
    [TESTROWS_WORD_CATEGORY] = {"category", 0, 0},
    [TESTROWS_WORD_IDENTIFIER] = {"identifier", 0, 0},
    [TESTROWS_WORD_OWNER] = {"owner", 0, 0},
    [TESTROWS_WORD_ERRORS] = {"errors", 0, 0},
    [TESTROWS_WORD_RESULTS] = {"results", 0, 0},
    [TESTROWS_WORD_STRINGS] = {"strings", 0, 0},
};

uint32_t testrows_word_of(core_str_t key) {
    for (uint32_t word = TESTROWS_WORD_ID; word < TESTROWS_WORDS; word++) {
        if (testrows_is(key, words[word].text)) {
            return word;
        }
    }
    return TESTROWS_WORD_NONE;
}

uint32_t testrows_bits(uint32_t first, uint32_t last) {
    uint32_t bits = 0;
    for (uint32_t word = first; word <= last; word++) {
        bits |= 1u << word;
    }
    return bits;
}

bool testrows_is_wanted(const testrows_scan *scan) {
    const word_row *row = &words[scan->word];
    uint32_t depth = scan->form == TESTROWS_TESTS ? row->tests_depth : row->checks_depth;
    return depth > 0u && depth == scan->depth;
}

void testrows_keep_text(testrows_scan *scan, uint32_t word, core_str_t text) {
    testrows_value *value = &scan->values[word];
    value->length = testrows_store(value->bytes, sizeof value->bytes, text);
    scan->met |= 1u << word;
}

bool testrows_can_keep(const testrows_scan *scan, const jpull_tok_t *token) {
    bool is_text = token->kind == JP_STRING || token->kind == JP_NUMBER;
    bool is_met = (scan->met & (1u << scan->word)) != 0u;
    return is_text && !is_met && !token->overlong && token->text.len <= TESTROWS_VALUE_BYTES;
}

bool testrows_keep(testrows_scan *scan, const jpull_tok_t *token) {
    if (!testrows_can_keep(scan, token)) return false;
    testrows_keep_text(scan, scan->word, token->text);
    return true;
}

core_str_t testrows_kept(const testrows_scan *scan, uint32_t word) {
    if ((scan->met & (1u << word)) == 0u) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){scan->values[word].bytes, scan->values[word].length};
}

void testrows_json_begin(testrows_scan *scan) {
    jpull_limits_t limits = {JPULL_DEPTH_CAP, SIZE_MAX, true};
    scan->met = 0;
    scan->word = TESTROWS_WORD_NONE;
    scan->depth = 0;
    scan->begun = false;
    scan->findings = 0;
    testrows_untell(&scan->told);
    scan->line_bad = !jpull_init(&scan->pull, scan->room, sizeof scan->room, &limits);
}

void testrows_json_feed(testrows_scan *scan, core_str_t piece, bool last) {
    scan->begun = scan->begun || core_str_trim(piece).len > 0u;
    scan->line_bad = !jpull_feed(&scan->pull, piece, last) || scan->line_bad;
}

bool testrows_json_next(testrows_scan *scan, jpull_tok_t *token) {
    jpull_kind_t kind = jpull_next(&scan->pull, token);
    if (kind == JP_ERROR) {
        scan->line_bad = true;
    }
    return kind < JP_END;
}
