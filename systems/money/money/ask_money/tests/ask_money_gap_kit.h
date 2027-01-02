#ifndef SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_GAP_KIT_H
#define SYSTEMS_MONEY_MONEY_ASK_MONEY_TESTS_ASK_MONEY_GAP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/ask_money/tests/ask_money_bench.h"

__attribute__((warn_unused_result)) const char *gap_kit_said(void);
__attribute__((warn_unused_result)) uint32_t gap_kit_facts(void);
__attribute__((warn_unused_result)) bool gap_kit_answers(uint16_t tool, const char *arguments,
                                                         uint8_t wanted, const char *words);
__attribute__((warn_unused_result)) bool gap_kit_done(uint16_t tool, const char *arguments, uint32_t seen);
__attribute__((warn_unused_result)) int64_t gap_kit_read_seen(void);
__attribute__((warn_unused_result)) bool gap_kit_done_seen(uint16_t tool, const char *arguments, int64_t seen);
__attribute__((warn_unused_result)) bool gap_kit_done_tool(uint16_t tool, const char *arguments);

#endif
