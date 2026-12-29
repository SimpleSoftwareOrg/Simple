#ifndef LIB_DS_VERBOOK_TESTS_VERBOOK_MODEL_H
#define LIB_DS_VERBOOK_TESTS_VERBOOK_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/verbook/verbook.h"

enum { VERBOOK_MODEL_RECORD = 5, VERBOOK_MODEL_VERSIONS = 24 };

typedef struct verbook_model_sums {
    uint64_t orders;
    uint64_t taken;
    uint64_t started;
    uint64_t gone_back;
    uint64_t barred;
    uint64_t with_two;
} verbook_model_sums;

extern verbook_model_sums verbook_model_total;

void verbook_model_begin(void);
__attribute__((warn_unused_result)) bool verbook_model_step(const uint8_t record[VERBOOK_MODEL_RECORD]);
__attribute__((warn_unused_result)) bool verbook_model_can_go_back(void);
__attribute__((warn_unused_result)) bool verbook_model_text_holds(void);
__attribute__((warn_unused_result)) bool verbook_model_same_text(const verbook *book, core_str_t text);
__attribute__((warn_unused_result)) verbook *verbook_model_book(void);

#endif
