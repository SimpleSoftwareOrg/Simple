#ifndef LIB_DS_WRITERIGHT_WRITERIGHT_H
#define LIB_DS_WRITERIGHT_WRITERIGHT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { WRITERIGHT_ROWS = 64 };

typedef enum {
    WRITERIGHT_BUILD = 1,
    WRITERIGHT_TOOLCHAIN,
    WRITERIGHT_HEADERS,
    WRITERIGHT_GATE,
    WRITERIGHT_EVENTS
} writeright_kind;

typedef struct writeright_row {
    core_str_t folder;
    writeright_kind kind;
} writeright_row;

typedef struct writeright_table {
    writeright_row rows[WRITERIGHT_ROWS];
    uint32_t count;
} writeright_table;

typedef struct writeright_open {
    core_str_t folder;
    uint64_t task;
} writeright_open;

typedef struct writeright_task {
    const core_str_t *folders;
    const writeright_open *opened;
    uint64_t number;
    uint32_t folder_count;
    uint32_t opened_count;
} writeright_task;

typedef enum {
    WRITERIGHT_NO_TABLE = 0,
    WRITERIGHT_YES,
    WRITERIGHT_BAD_PATH,
    WRITERIGHT_CLOSED,
    WRITERIGHT_TAKEN,
    WRITERIGHT_NOT_YOURS,
    WRITERIGHT_HOLDS
} writeright_verdict;

typedef struct writeright_answer {
    core_str_t folder;
    writeright_verdict verdict;
    writeright_kind kind;
} writeright_answer;

__attribute__((warn_unused_result)) uint32_t writeright_read(core_str_t text, writeright_table *table);
__attribute__((warn_unused_result)) uint32_t writeright_closed(writeright_table *table);
__attribute__((warn_unused_result)) writeright_answer writeright_may(const writeright_table *table, const writeright_task *task, core_str_t path);
void writeright_say(const writeright_answer *answer, core_buf_t *words);

#endif
