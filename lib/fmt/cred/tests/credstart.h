#ifndef LIB_FMT_CRED_TESTS_CREDSTART_H
#define LIB_FMT_CRED_TESTS_CREDSTART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { CREDSTART_COUNT = 8 };

core_str_t credstart_of(credfx_template *built, uint8_t choice, core_str_t rest);
bool credstart_forms(core_str_t template_bytes, uint8_t choice, uint32_t *forms);

#endif
