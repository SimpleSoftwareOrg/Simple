#ifndef LIB_FMT_LANDMARK_SRC_LANDMARK_CHECK_H
#define LIB_FMT_LANDMARK_SRC_LANDMARK_CHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/landmark/landmark.h"

__attribute__((warn_unused_result)) landmark_refusal landmark_refuse(landmark_fault fault, uint32_t line);
__attribute__((warn_unused_result)) bool landmark_starts_landing(core_str_t line);
__attribute__((warn_unused_result)) bool landmark_is_hex(core_str_t text);
__attribute__((warn_unused_result)) bool landmark_is_valid_path(core_str_t path);
__attribute__((warn_unused_result)) bool landmark_parse_u32(core_str_t text, size_t *cursor, uint32_t *value);
__attribute__((warn_unused_result)) size_t landmark_u32_digits(uint32_t value);
__attribute__((warn_unused_result)) bool landmark_change_seen(const landmark_mark *mark, uint32_t count, landmark_change entry);
__attribute__((warn_unused_result)) bool landmark_break_seen(const landmark_mark *mark, uint32_t count, core_str_t path);
__attribute__((warn_unused_result)) landmark_refusal landmark_check_message_r15(core_str_t text, uint32_t first_line);
__attribute__((warn_unused_result)) landmark_refusal landmark_add_break(core_str_t value, uint32_t line_number, landmark_mark *mark);
__attribute__((warn_unused_result)) landmark_refusal landmark_validate_mark(const landmark_mark *mark);

#endif
