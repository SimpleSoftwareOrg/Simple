#ifndef LIB_FMT_BUCKREAD_TESTS_BUCKREAD_KIT_H
#define LIB_FMT_BUCKREAD_TESTS_BUCKREAD_KIT_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/fmt/buckread/buckread.h"

const buckread_memory *buckread_kit_memory(void);
buckread_answer buckread_kit_read(core_str_t text, core_str_t package);
const char *buckread_kit_show(const char *text);
const char *buckread_kit_whole(const char *text, const char *package);
bool buckread_kit_write(char *text, size_t room);

#endif
