#ifndef LIB_FMT_BUCKREAD_TESTS_BUCKREAD_KIT_H
#define LIB_FMT_BUCKREAD_TESTS_BUCKREAD_KIT_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/fmt/buckread/buckread.h"

__attribute__((warn_unused_result)) const buckread_memory *buckread_kit_memory(void);
__attribute__((warn_unused_result)) buckread_answer buckread_kit_read(core_str_t text, core_str_t package);
__attribute__((warn_unused_result)) const char *buckread_kit_show(const char *text);
__attribute__((warn_unused_result)) const char *buckread_kit_whole(const char *text, const char *package);
__attribute__((warn_unused_result)) bool buckread_kit_write(char *text, size_t room);

#endif
