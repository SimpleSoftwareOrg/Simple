#ifndef LIB_VIEW_ARGCODE_TESTS_KIT_H
#define LIB_VIEW_ARGCODE_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/view/argcode/argcode.h"

typedef args_rc (*kit_reader)(args_reader *reader, const args_field *field, core_str_t *value);
typedef bool (*kit_valid)(core_str_t text);

typedef struct kit_row {
    const char *json;
    args_rc result;
    const char *text;
    const char *value;
} kit_row;

typedef struct kit_table {
    kit_reader read;
    const args_field *field;
    const kit_row *rows;
    size_t count;
} kit_table;

typedef enum { KIT_PLAIN = 0, KIT_COMPACTED } kit_plain;

__attribute__((warn_unused_result)) args_reader *argcode_kit_open(const char *json);
__attribute__((warn_unused_result)) args_reader *argcode_kit_open_full(const char *json);
__attribute__((warn_unused_result)) const char *argcode_kit_text(void);
__attribute__((warn_unused_result)) const char *argcode_kit_rows(const kit_table *table);
__attribute__((warn_unused_result)) const char *kit_agree(const kit_table *table, kit_valid valid, kit_plain plain);

#endif
