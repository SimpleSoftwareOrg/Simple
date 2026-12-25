#ifndef LIB_FMT_ALARMLINE_SRC_ALARMLINE_RULES_H
#define LIB_FMT_ALARMLINE_SRC_ALARMLINE_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/alarmline/alarmline.h"

bool alarmline_name_ok(core_str_t name);
bool alarmline_text_ok(core_str_t text, size_t least, size_t most);
bool alarmline_ok(const alarmline *alarm);
bool alarmline_take_fields(core_str_t *rest, core_str_t *fields, uint32_t count);
bool alarmline_number(core_str_t field, uint64_t *number);

#endif
