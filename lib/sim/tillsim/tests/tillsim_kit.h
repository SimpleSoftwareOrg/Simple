#ifndef LIB_SIM_TILLSIM_TESTS_TILLSIM_KIT_H
#define LIB_SIM_TILLSIM_TESTS_TILLSIM_KIT_H

#include "lib/sim/tillsim/tillsim.h"

enum { TILLSIM_KIT_REFERENCE = 101, TILLSIM_KIT_SELLER = 7 };

extern tillsim tillsim_kit_till;
extern int64_t tillsim_kit_now_ms;

void tillsim_kit_begin(void);
tillsim_answer tillsim_kit_call(const tillsim_call *call);
uint32_t tillsim_kit_open(void);
tillsim_answer tillsim_kit_add(uint32_t sale, int32_t price_cents, uint16_t pieces, uint8_t percent_off);
tillsim_answer tillsim_kit_close(uint32_t sale, uint8_t way);
tillsim_answer tillsim_kit_look(uint32_t sale);
tillsim_answer tillsim_kit_search(uint32_t reference, bool all_states);
uint32_t tillsim_kit_filled(void);
uint32_t tillsim_kit_answers_until(int64_t end_ms);

#endif
