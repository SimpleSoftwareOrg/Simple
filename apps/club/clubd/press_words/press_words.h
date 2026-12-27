#ifndef APPS_CLUB_CLUBD_PRESS_WORDS_PRESS_WORDS_H
#define APPS_CLUB_CLUBD_PRESS_WORDS_PRESS_WORDS_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/press/press.h"

const char *press_words(uint16_t family, uint16_t action, press_status status, core_str_t told);

#endif
