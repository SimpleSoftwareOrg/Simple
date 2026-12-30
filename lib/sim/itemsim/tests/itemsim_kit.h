#ifndef LIB_SIM_ITEMSIM_TESTS_ITEMSIM_KIT_H
#define LIB_SIM_ITEMSIM_TESTS_ITEMSIM_KIT_H

#include "lib/sim/itemsim/itemsim.h"

extern itemsim_runner itemsim_kit_runner;

void itemsim_kit_reset(void);
__attribute__((warn_unused_result)) itemsim_error itemsim_kit_apply(const itemsim_fact *fact);
__attribute__((warn_unused_result)) itemsim_error itemsim_kit_do(itemsim_fact_kind kind, uint32_t minute);
__attribute__((warn_unused_result)) itemsim_error itemsim_kit_move(uint32_t minute, stagetable_step stage);
__attribute__((warn_unused_result)) itemsim_error itemsim_kit_step(uint32_t minute, uint64_t step, stagetable_step stage);
__attribute__((warn_unused_result)) itemsim_error itemsim_kit_ask(uint32_t minute, uint64_t ask, askbook_kind kind);
__attribute__((warn_unused_result)) itemsim_error itemsim_kit_answer(uint32_t minute, uint64_t ask, askbook_answer answer);
__attribute__((warn_unused_result)) itemsim_error itemsim_kit_to_others(uint32_t minute);
__attribute__((warn_unused_result)) itemsim_error itemsim_kit_critics(uint64_t item, uint64_t step);
__attribute__((warn_unused_result)) itemsim_error itemsim_kit_open_item(uint64_t item, uint64_t cause, stagetable_kind table_kind, bool has_screen);

#endif
