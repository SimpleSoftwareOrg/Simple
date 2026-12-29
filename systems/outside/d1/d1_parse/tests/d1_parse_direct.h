#ifndef SYSTEMS_OUTSIDE_D1_D1_PARSE_TESTS_D1_PARSE_DIRECT_H
#define SYSTEMS_OUTSIDE_D1_D1_PARSE_TESTS_D1_PARSE_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

__attribute__((warn_unused_result)) bool d1_parse_direct_open(void);
void direct_forget(void);
void direct_blob(core_str_t body, const unsigned char hash[OUTCALL_HASH_BYTES]);
__attribute__((warn_unused_result)) uint64_t d1_parse_direct_fold(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) bool direct_step(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) uint32_t d1_parse_direct_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t d1_parse_direct_total(void);
__attribute__((warn_unused_result)) uint32_t direct_most_windows(void);
__attribute__((warn_unused_result)) const unsigned char *direct_record(uint16_t kind, uint32_t nth, uint32_t *length, uint64_t *seq);
__attribute__((warn_unused_result)) bool direct_result(outcall_result *result);
__attribute__((warn_unused_result)) const d1_parse_walk *direct_walk(void);
__attribute__((warn_unused_result)) const d1_parse_brands *direct_brands(void);
__attribute__((warn_unused_result)) uint64_t d1_parse_direct_go(uint16_t operation, const void *arg);
__attribute__((warn_unused_result)) bool direct_answer_blob(core_str_t body);
__attribute__((warn_unused_result)) bool direct_answer_inline(uint16_t status, core_str_t body);
__attribute__((warn_unused_result)) const unsigned char *direct_at(uint32_t index, uint16_t *kind, uint32_t *length);
__attribute__((warn_unused_result)) outcall_answered direct_answered_of(void);
__attribute__((warn_unused_result)) bool d1_parse_direct_answered(const outcall_answered *answered, core_str_t body);
void direct_refuse_at(uint32_t nth);
__attribute__((warn_unused_result)) bool direct_tick(void);
__attribute__((warn_unused_result)) uint8_t direct_walk_call(uint16_t operation, const void *arg, core_str_t body, void *done);
__attribute__((warn_unused_result)) uint32_t direct_ticks(void);

#endif
