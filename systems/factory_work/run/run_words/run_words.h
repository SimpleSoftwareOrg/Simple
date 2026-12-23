#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_WORDS_RUN_WORDS_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_WORDS_RUN_WORDS_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_names/run_names.h"

void run_words_put(core_buf_t *into, const char *word);
void run_words_count(core_buf_t *into, const char *before, uint64_t count, const char *after);
void run_words_amount(core_buf_t *into, uint64_t amount);
void run_words_span(core_buf_t *into, uint64_t seconds);
void run_words_reason(core_buf_t *into, uint8_t stage, uint8_t reason);
void run_words_verdict(core_buf_t *into, uint8_t verdict);
void run_words_agent(core_buf_t *into, uint8_t outcome, uint8_t cause);

#endif
