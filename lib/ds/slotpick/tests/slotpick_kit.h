#ifndef LIB_DS_SLOTPICK_TESTS_SLOTPICK_KIT_H
#define LIB_DS_SLOTPICK_TESTS_SLOTPICK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/slotpick/slotpick.h"

typedef enum slotpick_kit_project { SLOTPICK_KIT_NOBODY = 0, SLOTPICK_KIT_NORTH, SLOTPICK_KIT_SOUTH, SLOTPICK_KIT_WEST } slotpick_kit_project;

typedef struct slotpick_kit_case {
    slotpick_slot slots[SLOTPICK_SLOTS];
    uint32_t count;
    slotpick_question question;
} slotpick_kit_case;

__attribute__((warn_unused_result)) slotpick_digest slotpick_kit_digest(uint8_t mark);
void slotpick_kit_begin(slotpick_kit_case *given);
__attribute__((warn_unused_result)) slotpick_slot *slotpick_kit_add(slotpick_kit_case *given, slotpick_kit_project project, uint64_t used_s);
__attribute__((warn_unused_result)) slotpick_answer slotpick_kit_ask(const slotpick_kit_case *given);
__attribute__((warn_unused_result)) bool slotpick_kit_says(const slotpick_kit_case *given, slotpick_kind kind, slotpick_reason reason, uint32_t slot);

#endif
