#ifndef LIB_DS_GUARDFILES_GUARDFILES_H
#define LIB_DS_GUARDFILES_GUARDFILES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    GUARDFILES_LIST_LINES = 256,
    GUARDFILES_FILE_BYTES = 1048576,
    GUARDFILES_ROWS = 65536,
    GUARDFILES_TABLES = 1024,
    GUARDFILES_COLUMNS = 32,
    GUARDFILES_LOOSER_WORDS = 8,
    GUARDFILES_NAME_BYTES = 256
};

typedef enum {
    GUARDFILES_NOT_PROTECTED = 0,
    GUARDFILES_EQUAL,
    GUARDFILES_STRICTER,
    GUARDFILES_LOOSER,
    GUARDFILES_NOT_KNOWN,
    GUARDFILES_JUDGE
} guardfiles_answer;

typedef enum {
    GUARDFILES_ASK_NOBODY = 0,
    GUARDFILES_ASK_TWO_READERS,
    GUARDFILES_ASK_OWNER,
    GUARDFILES_ASK_JUDGECHANGE
} guardfiles_ask;

typedef struct guardfiles_file {
    const char *bytes;
    uint32_t size;
    bool there;
} guardfiles_file;

typedef struct guardfiles_change {
    core_str_t path;
    guardfiles_file before;
    guardfiles_file after;
} guardfiles_change;

typedef struct guardfiles_input {
    core_str_t list_path;
    guardfiles_file list;
    const guardfiles_change *changes;
    uint32_t change_count;
} guardfiles_input;

typedef struct guardfiles_row {
    uint32_t at;
    uint32_t size;
    uint32_t key;
    uint32_t table;
    uint32_t kind;
} guardfiles_row;

typedef struct guardfiles_table {
    uint32_t at;
    uint32_t size;
    uint32_t place;
    bool many;
} guardfiles_table;

typedef struct guardfiles_rule {
    core_str_t path;
    core_str_t keys;
    core_str_t looser_words;
    uint32_t way;
    uint32_t numbers;
    uint32_t words;
    uint32_t looser;
} guardfiles_rule;

typedef struct guardfiles_side {
    guardfiles_row rows[GUARDFILES_ROWS];
    guardfiles_table tables[GUARDFILES_TABLES];
    const char *bytes;
    uint32_t size;
    uint32_t row_count;
    uint32_t table_count;
    bool broken;
} guardfiles_side;

typedef struct guardfiles_space {
    guardfiles_side before;
    guardfiles_side after;
    guardfiles_rule rules[GUARDFILES_LIST_LINES];
    uint32_t rule_count;
} guardfiles_space;

void guardfiles_judge_each(guardfiles_space *space, const guardfiles_input *input, guardfiles_answer *answers);
__attribute__((warn_unused_result)) guardfiles_answer guardfiles_judge(guardfiles_space *space, const guardfiles_input *input, guardfiles_answer *answers);
__attribute__((warn_unused_result)) guardfiles_ask guardfiles_asks(guardfiles_answer answer);

#endif
