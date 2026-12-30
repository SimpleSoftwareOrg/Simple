#ifndef SYSTEMS_DESK_SHARED_KEY_PLAN_KEY_PLAN_H
#define SYSTEMS_DESK_SHARED_KEY_PLAN_KEY_PLAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/desk/shared/key_plan/key_codes.h"

enum { KEY_PLAN_STEPS_MAX = 24 };

typedef struct key_plan_step {
    uint16_t key_code;
    uint8_t pressed;
    uint8_t reserved;
} key_plan_step;

enum { KEY_PLAN_NUMBER_CLOSE_KEY = GUEST_KEY_SPACE };

__attribute__((warn_unused_result)) bool key_plan_needs_number(uint32_t code_point);
__attribute__((warn_unused_result)) bool key_plan_goes_in(uint32_t code_point);
__attribute__((warn_unused_result)) uint32_t key_plan_decode(const uint8_t *bytes, size_t length, uint32_t *code_point);
__attribute__((warn_unused_result)) uint32_t key_plan_code_point(uint32_t code_point, key_plan_step steps[KEY_PLAN_STEPS_MAX]);
__attribute__((warn_unused_result)) bool key_plan_text_count(const uint8_t *bytes, size_t length, uint64_t *count);
__attribute__((warn_unused_result)) bool key_plan_layout_key(uint16_t key_code);

#endif
