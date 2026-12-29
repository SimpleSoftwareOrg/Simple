#ifndef LIB_DS_STEPKEY_SRC_STEPKEY_INTERNAL_H
#define LIB_DS_STEPKEY_SRC_STEPKEY_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/ds/stepkey/stepkey.h"

enum { STEPKEY_NUMBER_BYTES = 8, STEPKEY_BYTE_BITS = 8, STEPKEY_BYTE_MASK = 0xFF };

typedef struct stepkey_table {
    char *rows;
    size_t count;
    size_t row_bytes;
} stepkey_table;

__attribute__((warn_unused_result)) stepkey_table stepkey_pairs_table(stepkey_pair *pairs, size_t count);
__attribute__((warn_unused_result)) stepkey_table stepkey_files_table(stepkey_file *files, size_t count);
__attribute__((warn_unused_result)) stepkey_table stepkey_names_table(core_str_t *names, size_t count);
__attribute__((warn_unused_result)) stepkey_refusal stepkey_table_check(const stepkey_table *table);
void stepkey_table_sort(const stepkey_table *table);

__attribute__((warn_unused_result)) stepkey_refusal stepkey_check(const stepkey_step *step);
__attribute__((warn_unused_result)) stepkey_refusal stepkey_result_check(const stepkey_result *result);

#endif
