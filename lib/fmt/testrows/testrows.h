#ifndef LIB_FMT_TESTROWS_TESTROWS_H
#define LIB_FMT_TESTROWS_TESTROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"

enum {
    TESTROWS_TARGET_BYTES = 512,
    TESTROWS_NAME_BYTES = 256,
    TESTROWS_FILE_BYTES = 256,
    TESTROWS_ROOT_BYTES = 256,
    TESTROWS_TEXT_BYTES = 400,
    TESTROWS_HEX = 64,
    TESTROWS_KEYS = 32,
    TESTROWS_ERRORS = 32,
    TESTROWS_VALUE_BYTES = 1024,
    TESTROWS_ROOM = 65536,
    TESTROWS_WORDS = 24
};

typedef enum testrows_form { TESTROWS_TESTS = 1, TESTROWS_FUZZ, TESTROWS_REPORT, TESTROWS_CHECKS, TESTROWS_COMPILER } testrows_form;

typedef enum testrows_what { TESTROWS_IS_TEST = 1, TESTROWS_IS_TARGET, TESTROWS_IS_ERROR, TESTROWS_IS_CHECK, TESTROWS_IS_END } testrows_what;

typedef enum testrows_status {
    TESTROWS_PASS = 1,
    TESTROWS_FAIL,
    TESTROWS_CRASH,
    TESTROWS_TIMEOUT,
    TESTROWS_SKIP,
    TESTROWS_NOT_RUN,
    TESTROWS_LEFT_OUT
} testrows_status;

typedef enum testrows_trouble {
    TESTROWS_FINE = 0,
    TESTROWS_EMPTY,
    TESTROWS_BROKEN,
    TESTROWS_CUT,
    TESTROWS_NUMBERS,
    TESTROWS_BEHIND,
    TESTROWS_TWO_WORDS
} testrows_trouble;

typedef struct testrows_given {
    core_str_t target;
    core_str_t root;
} testrows_given;

typedef struct testrows_row {
    testrows_what what;
    testrows_status status;
    core_str_t target;
    core_str_t name;
    core_str_t text;
    core_str_t file;
    uint32_t line;
    uint32_t column;
    core_str_t version;
    uint64_t milliseconds;
    bool has_time;
    uint32_t findings;
    uint32_t key_count;
    core_str_t keys;
} testrows_row;

typedef struct testrows_value {
    size_t length;
    char bytes[TESTROWS_VALUE_BYTES];
} testrows_value;

typedef struct testrows_spot {
    uint32_t line;
    uint32_t column;
    size_t file_length;
    char file[TESTROWS_FILE_BYTES];
} testrows_spot;

typedef struct testrows_told {
    size_t text_length;
    char text[TESTROWS_TEXT_BYTES];
    testrows_spot spot;
} testrows_told;

typedef struct testrows_held {
    uint64_t message;
    uint64_t details;
    uint32_t rank;
    size_t target_length;
    size_t name_length;
    char target[TESTROWS_TARGET_BYTES];
    char name[TESTROWS_NAME_BYTES];
    testrows_told told;
} testrows_held;

typedef struct testrows_scan {
    testrows_form form;
    testrows_trouble trouble;
    jpull_t pull;
    char room[TESTROWS_ROOM];
    size_t room_used;
    char target[TESTROWS_TARGET_BYTES];
    char root[TESTROWS_ROOT_BYTES];
    size_t target_length;
    size_t root_length;
    testrows_value values[TESTROWS_WORDS];
    uint32_t met;
    uint32_t word;
    uint32_t depth;
    uint32_t section;
    uint32_t errors_depth;
    bool begun;
    bool line_bad;
    bool any_line;
    bool ended;
    bool flushed;
    bool told_end;
    uint64_t line_count;
    uint64_t tests;
    uint64_t passed;
    uint32_t findings;
    char keys[TESTROWS_KEYS * TESTROWS_HEX];
    testrows_told told;
    uint32_t frames;
    bool is_same;
    uint64_t string_id;
    bool strings_seen;
    bool said_success;
    bool success;
    bool said_whole;
    char present[TESTROWS_TARGET_BYTES];
    size_t present_length;
    bool present_good;
    bool own;
    char waits[TESTROWS_TARGET_BYTES];
    size_t waits_length;
    testrows_held held[TESTROWS_ERRORS];
    uint32_t held_count;
    uint32_t held_told;
    uint64_t errors_left;
} testrows_scan;

__attribute__((warn_unused_result)) bool testrows_begin(testrows_scan *scan, testrows_form form, testrows_given given);
__attribute__((warn_unused_result)) bool testrows_feed(testrows_scan *scan, core_str_t *rest, testrows_row *row);
__attribute__((warn_unused_result)) bool testrows_finish(testrows_scan *scan, testrows_row *row);
__attribute__((warn_unused_result)) core_str_t testrows_status_word(testrows_status status);

#endif
