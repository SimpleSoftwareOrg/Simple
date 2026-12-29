#ifndef LIB_FMT_CHECKREPORT_CHECKREPORT_H
#define LIB_FMT_CHECKREPORT_CHECKREPORT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    CHECKREPORT_BYTES = 262144,
    CHECKREPORT_HASH_BYTES = 32,
    CHECKREPORT_FIND_MAX = 64,
    CHECKREPORT_EXAMPLE_MAX = 32,
    CHECKREPORT_RULE_MAX = 64,
    CHECKREPORT_FILE_MAX = 512,
    CHECKREPORT_NUMBER_MAX = 9999
};

typedef enum checkreport_reason {
    CHECKREPORT_FINE = 0,
    CHECKREPORT_NO_TEXT,
    CHECKREPORT_TOO_LONG,
    CHECKREPORT_CUT,
    CHECKREPORT_BAD_VERSION,
    CHECKREPORT_UNKNOWN_WORD,
    CHECKREPORT_BAD_LINE,
    CHECKREPORT_TWICE,
    CHECKREPORT_TOO_MANY,
    CHECKREPORT_BAD_END,
    CHECKREPORT_AFTER_END,
    CHECKREPORT_MISSING,
    CHECKREPORT_CONTRADICTION,
    CHECKREPORT_NO_ROOM
} checkreport_reason;

typedef enum checkreport_result { CHECKREPORT_EXAMPLE_PASSED = 1, CHECKREPORT_EXAMPLE_FAILED, CHECKREPORT_EXAMPLE_NOT_RUN } checkreport_result;

typedef enum checkreport_answer { CHECKREPORT_PASSED = 1, CHECKREPORT_FINDS, CHECKREPORT_DID_NOT_SAY } checkreport_answer;

typedef enum checkreport_silence {
    CHECKREPORT_NOT_SILENT = 0,
    CHECKREPORT_NOT_READ,
    CHECKREPORT_OTHER_CHECK,
    CHECKREPORT_OTHER_INPUT,
    CHECKREPORT_NOTHING_EXPECTED,
    CHECKREPORT_NOT_COVERED
} checkreport_silence;

typedef enum checkreport_protected {
    CHECKREPORT_PROTECTED_NOT_SAID = 0,
    CHECKREPORT_PROTECTED_NOBODY,
    CHECKREPORT_PROTECTED_READERS,
    CHECKREPORT_PROTECTED_OWNER,
    CHECKREPORT_PROTECTED_JUDGE
} checkreport_protected;

typedef struct checkreport_find {
    core_str_t place;
    core_str_t rule;
    core_str_t text;
    uint32_t line;
} checkreport_find;

typedef struct checkreport_example {
    uint32_t number;
    checkreport_result result;
    uint32_t line;
} checkreport_example;

typedef struct checkreport_rule {
    core_str_t text;
    uint32_t number;
    uint32_t line;
    bool checked;
} checkreport_rule;

typedef struct checkreport_file {
    core_str_t path;
    uint64_t bytes;
    uint8_t hash[CHECKREPORT_HASH_BYTES];
    uint32_t line;
} checkreport_file;

typedef struct checkreport {
    core_str_t check;
    core_str_t tool;
    uint8_t input[CHECKREPORT_HASH_BYTES];
    uint32_t expected;
    uint32_t covered;
    uint32_t finds;
    checkreport_protected protected_by;
    uint32_t find_count;
    uint32_t example_count;
    uint32_t rule_count;
    uint32_t file_count;
    bool whole;
    checkreport_find find[CHECKREPORT_FIND_MAX];
    checkreport_example example[CHECKREPORT_EXAMPLE_MAX];
    checkreport_rule rule[CHECKREPORT_RULE_MAX];
    checkreport_file file[CHECKREPORT_FILE_MAX];
} checkreport;

typedef struct checkreport_refusal {
    checkreport_reason reason;
    uint32_t line;
} checkreport_refusal;

typedef struct checkreport_judgement {
    checkreport_answer answer;
    checkreport_silence why;
    uint32_t not_run;
    uint32_t not_checked;
} checkreport_judgement;

__attribute__((warn_unused_result)) checkreport_reason checkreport_write(const checkreport *report, core_buf_t *into);
__attribute__((warn_unused_result)) bool checkreport_read(core_str_t text, checkreport *report, checkreport_refusal *refusal);
__attribute__((warn_unused_result)) checkreport_judgement checkreport_judge(const checkreport *report, core_str_t check,
                                                                            const uint8_t input[CHECKREPORT_HASH_BYTES]);

#endif
