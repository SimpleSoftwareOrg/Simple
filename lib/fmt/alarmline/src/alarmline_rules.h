#ifndef LIB_FMT_ALARMLINE_SRC_ALARMLINE_RULES_H
#define LIB_FMT_ALARMLINE_SRC_ALARMLINE_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/alarmline/alarmline.h"

__attribute__((warn_unused_result)) bool alarmline_name_ok(core_str_t name);
__attribute__((warn_unused_result)) bool alarmline_text_ok(core_str_t text, size_t least, size_t most);
__attribute__((warn_unused_result)) bool alarmline_ok(const alarmline *alarm);
__attribute__((warn_unused_result)) bool alarmline_take_fields(core_str_t *rest, core_str_t *fields, uint32_t count);
__attribute__((warn_unused_result)) bool alarmline_number(core_str_t field, uint64_t *number);

#endif
