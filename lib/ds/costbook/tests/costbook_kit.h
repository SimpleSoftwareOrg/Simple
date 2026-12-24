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

void kit_begin(uint32_t capacity);
demand kit_nothing(void);
demand kit_run(uint32_t run_ms);
demand kit_memory(uint32_t memory_kib);
costbook_end kit_end(uint64_t kind, demand used);
costbook_question kit_question(uint64_t kind);
bool kit_add(const costbook_end *end);
bool kit_add_used(uint64_t kind, demand used);
kit_answer kit_ask(const costbook_question *question);
kit_answer kit_ask_kind(uint64_t kind);
uint32_t kit_used_rows(void);
bool kit_outside_untouched(void);

#endif
