#ifndef TOOLS_LAKE_COMMAND_KIND_TESTS_KIND_KIT_H
#define TOOLS_LAKE_COMMAND_KIND_TESTS_KIND_KIT_H

#include <stddef.h>

#include "tools/lake/command/kind/command_kind.h"

const char *kind_of_bytes(const char *text, size_t length);
const char *kind_of(const char *text);

#endif
