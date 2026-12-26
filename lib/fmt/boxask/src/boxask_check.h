#ifndef LIB_FMT_BOXASK_SRC_BOXASK_CHECK_H
#define LIB_FMT_BOXASK_SRC_BOXASK_CHECK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/boxask/boxask.h"

boxask_refusal boxask_check(const boxask *ask);
core_str_t boxask_place(const boxask *ask, uint32_t index);
bool boxask_within(core_str_t path, core_str_t outer);
bool boxask_ends(core_str_t text, const char *tail);
bool boxask_is_path(core_str_t path);
bool boxask_is_image(core_str_t image);
bool boxask_is_program(core_str_t word);
bool boxask_is_reserved(core_str_t place);
bool boxask_numbers_hold(const uint64_t numbers[BOXASK_NUMBERS]);

#endif
