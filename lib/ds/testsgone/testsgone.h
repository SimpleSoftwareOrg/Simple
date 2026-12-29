#ifndef LIB_DS_TESTSGONE_TESTSGONE_H
#define LIB_DS_TESTSGONE_TESTSGONE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { TESTSGONE_TESTS = 65536, TESTSGONE_NAMES = 16 };

typedef struct testsgone_test {
    core_str_t target;
    core_str_t name;
} testsgone_test;

typedef struct testsgone_list {
    const testsgone_test *tests;
    uint32_t count;
} testsgone_list;

typedef enum testsgone_kind { TESTSGONE_NO_KIND = 0, TESTSGONE_MOVED, TESTSGONE_REPLACED, TESTSGONE_GONE } testsgone_kind;

typedef struct testsgone_word {
    testsgone_test test;
    testsgone_list names;
    core_str_t folder;
    testsgone_kind kind;
    uint32_t reader_model;
    bool folder_is_gone;
    bool reader_agrees;
} testsgone_word;

typedef struct testsgone_change {
    testsgone_list before;
    testsgone_list after;
    const testsgone_word *words;
    uint32_t word_count;
    uint32_t writer_model;
} testsgone_change;

typedef enum testsgone_reason {
    TESTSGONE_NO_WORD = 0,
    TESTSGONE_UNKNOWN_KIND,
    TESTSGONE_WRONG_COUNT,
    TESTSGONE_NEW_MISSING,
    TESTSGONE_NEW_IS_OLD,
    TESTSGONE_OTHER_FOLDER,
    TESTSGONE_FOLDER_STANDS,
    TESTSGONE_NOT_AGREED,
    TESTSGONE_MODEL_UNKNOWN,
    TESTSGONE_SAME_MODEL,
    TESTSGONE_EXPLAINED
} testsgone_reason;

typedef struct testsgone_finding {
    uint32_t test;
    testsgone_reason reason;
} testsgone_finding;

typedef enum testsgone_rc {
    TESTSGONE_TOO_MANY = 0,
    TESTSGONE_BEFORE_NOT_SORTED,
    TESTSGONE_AFTER_NOT_SORTED,
    TESTSGONE_WORDS_NOT_SORTED,
    TESTSGONE_LOOKED
} testsgone_rc;

typedef struct testsgone_report {
    testsgone_rc rc;
    uint32_t place;
    uint32_t gone;
    uint32_t refused;
} testsgone_report;

__attribute__((warn_unused_result)) testsgone_report testsgone_look(const testsgone_change *change, testsgone_finding *findings, uint32_t room);

#endif
