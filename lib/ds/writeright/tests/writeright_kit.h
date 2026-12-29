#ifndef LIB_DS_WRITERIGHT_TESTS_WRITERIGHT_KIT_H
#define LIB_DS_WRITERIGHT_TESTS_WRITERIGHT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/writeright/writeright.h"

typedef struct writeright_kit_facts {
    const char *folder;
    const char *path;
    const writeright_open *opened;
    uint32_t opened_count;
    uint64_t number;
} writeright_kit_facts;

typedef struct writeright_kit_want {
    writeright_verdict verdict;
    const char *folder;
    writeright_kind kind;
} writeright_kit_want;

__attribute__((warn_unused_result)) const writeright_table *writeright_kit_table(void);
__attribute__((warn_unused_result)) writeright_answer writeright_kit_ask(const writeright_table *table, const writeright_kit_facts *facts);
__attribute__((warn_unused_result)) bool writeright_kit_is(writeright_answer answer, writeright_kit_want want);

#endif
