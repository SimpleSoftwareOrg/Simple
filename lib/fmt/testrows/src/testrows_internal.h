#ifndef LIB_FMT_TESTROWS_SRC_TESTROWS_INTERNAL_H
#define LIB_FMT_TESTROWS_SRC_TESTROWS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/testrows/testrows.h"

enum {
    TESTROWS_WORD_NONE = 0,
    TESTROWS_WORD_ID,
    TESTROWS_WORD_STATUS,
    TESTROWS_WORD_REASON,
    TESTROWS_WORD_TOTAL,
    TESTROWS_WORD_PASSED,
    TESTROWS_WORD_CHECK,
    TESTROWS_WORD_VERSION,
    TESTROWS_WORD_SAID,
    TESTROWS_WORD_TIME,
    TESTROWS_WORD_KEY,
    TESTROWS_WORD_RULE,
    TESTROWS_WORD_FILE,
    TESTROWS_WORD_FUNCTION,
    TESTROWS_WORD_SUCCESS,
    TESTROWS_WORD_TRUNCATED,
    TESTROWS_WORD_MESSAGE,
    TESTROWS_WORD_DETAILS,
    TESTROWS_WORD_CATEGORY,
    TESTROWS_WORD_IDENTIFIER,
    TESTROWS_WORD_OWNER,
    TESTROWS_WORD_ERRORS,
    TESTROWS_WORD_RESULTS,
    TESTROWS_WORD_STRINGS
};

void testrows_note(testrows_scan *scan, testrows_trouble trouble);
void testrows_row_begin(const testrows_scan *scan, testrows_row *row, testrows_what what, testrows_status status);
void testrows_row_told(testrows_row *row, const testrows_told *told);

__attribute__((warn_unused_result)) bool testrows_is(core_str_t text, const char *word);
__attribute__((warn_unused_result)) bool testrows_starts(core_str_t text, const char *word);
__attribute__((warn_unused_result)) size_t testrows_store(char *into, size_t room, core_str_t source);
__attribute__((warn_unused_result)) size_t testrows_find_last(core_str_t text, const char *sign);
__attribute__((warn_unused_result)) core_str_t testrows_behind(core_str_t text, size_t place);
__attribute__((warn_unused_result)) core_str_t testrows_first_word(core_str_t text);
void testrows_untell(testrows_told *told);
void testrows_tell(const testrows_scan *scan, testrows_told *told, const char *gap, core_str_t source);
void testrows_path(const testrows_scan *scan, core_str_t word, testrows_spot *spot);
void testrows_spot_at(const testrows_scan *scan, core_str_t word, testrows_spot *spot);
__attribute__((warn_unused_result)) bool testrows_place(const testrows_scan *scan, core_str_t word, testrows_spot *spot);

void testrows_json_begin(testrows_scan *scan);
void testrows_json_feed(testrows_scan *scan, core_str_t piece, bool last);
__attribute__((warn_unused_result)) bool testrows_json_next(testrows_scan *scan, jpull_tok_t *token);
__attribute__((warn_unused_result)) uint32_t testrows_word_of(core_str_t key);
__attribute__((warn_unused_result)) uint32_t testrows_bits(uint32_t first, uint32_t last);
__attribute__((warn_unused_result)) bool testrows_is_wanted(const testrows_scan *scan);
void testrows_keep_text(testrows_scan *scan, uint32_t word, core_str_t text);
__attribute__((warn_unused_result)) bool testrows_can_keep(const testrows_scan *scan, const jpull_tok_t *token);
__attribute__((warn_unused_result)) bool testrows_keep(testrows_scan *scan, const jpull_tok_t *token);
__attribute__((warn_unused_result)) core_str_t testrows_kept(const testrows_scan *scan, uint32_t word);

__attribute__((warn_unused_result)) bool testrows_line_piece(testrows_scan *scan, core_str_t piece, bool last, testrows_row *row);
void testrows_lines_end(testrows_scan *scan);

void testrows_fuzz_line(testrows_scan *scan, core_str_t line);
__attribute__((warn_unused_result)) bool testrows_fuzz_end(testrows_scan *scan, testrows_row *row);

__attribute__((warn_unused_result)) bool testrows_sentence(const testrows_scan *scan, core_str_t line, testrows_told *told);
__attribute__((warn_unused_result)) bool testrows_compiler_line(testrows_scan *scan, core_str_t line, testrows_row *row);

__attribute__((warn_unused_result)) bool testrows_report_piece(testrows_scan *scan, core_str_t piece, bool last, testrows_row *row);
__attribute__((warn_unused_result)) bool testrows_report_held(testrows_scan *scan, testrows_row *row);
void testrows_report_end(testrows_scan *scan);

#endif
