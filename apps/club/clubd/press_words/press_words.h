#ifndef APPS_CLUB_CLUBD_PRESS_WORDS_PRESS_WORDS_H
#define APPS_CLUB_CLUBD_PRESS_WORDS_PRESS_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/press/press.h"

__attribute__((warn_unused_result)) const char *press_words(uint16_t family, uint16_t action, press_status status, core_str_t told);
__attribute__((warn_unused_result)) bool press_words_row_at(uint32_t table, uint32_t index, const char **start, const char **part);

#endif
