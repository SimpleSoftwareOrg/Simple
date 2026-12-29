#ifndef LIB_FMT_BOXASK_SRC_BOXASK_CHECK_H
#define LIB_FMT_BOXASK_SRC_BOXASK_CHECK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/boxask/boxask.h"

__attribute__((warn_unused_result)) boxask_refusal boxask_check(const boxask *ask);
__attribute__((warn_unused_result)) core_str_t boxask_place(const boxask *ask, uint32_t index);
__attribute__((warn_unused_result)) bool boxask_within(core_str_t path, core_str_t outer);
__attribute__((warn_unused_result)) bool boxask_ends(core_str_t text, const char *tail);
__attribute__((warn_unused_result)) bool boxask_is_path(core_str_t path);
__attribute__((warn_unused_result)) bool boxask_is_image(core_str_t image);
__attribute__((warn_unused_result)) bool boxask_is_program(core_str_t word);
__attribute__((warn_unused_result)) bool boxask_is_reserved(core_str_t place);
__attribute__((warn_unused_result)) bool boxask_numbers_hold(const uint64_t numbers[BOXASK_NUMBERS]);

#endif
