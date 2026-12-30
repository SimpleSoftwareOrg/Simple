#ifndef LIB_DS_COSTBOOK_TESTS_COSTBOOK_KIT_H
#define LIB_DS_COSTBOOK_TESTS_COSTBOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/costbook/costbook.h"
#include "lib/ds/demand/demand.h"

enum { KIT_CAPACITY = 4096, KIT_KIND = 77, KIT_CLASS = 3, KIT_MARGIN = 32768 };

typedef struct kit_answer {
    demand value;
    costbook_source source;
} kit_answer;

void costbook_kit_begin(uint32_t capacity);
__attribute__((warn_unused_result)) demand kit_nothing(void);
__attribute__((warn_unused_result)) demand costbook_kit_run(uint32_t run_ms);
__attribute__((warn_unused_result)) demand costbook_kit_memory(uint32_t memory_kib);
__attribute__((warn_unused_result)) costbook_end costbook_kit_end(uint64_t kind, demand used);
__attribute__((warn_unused_result)) costbook_question costbook_kit_question(uint64_t kind);
__attribute__((warn_unused_result)) bool costbook_kit_add(const costbook_end *end);
__attribute__((warn_unused_result)) bool kit_add_used(uint64_t kind, demand used);
__attribute__((warn_unused_result)) kit_answer costbook_kit_ask(const costbook_question *question);
__attribute__((warn_unused_result)) kit_answer costbook_kit_ask_kind(uint64_t kind);
__attribute__((warn_unused_result)) uint32_t kit_used_rows(void);
__attribute__((warn_unused_result)) bool kit_outside_untouched(void);

#endif
