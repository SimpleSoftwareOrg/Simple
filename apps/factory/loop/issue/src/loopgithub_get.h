#ifndef APPS_FACTORY_LOOP_ISSUE_SRC_LOOPGITHUB_GET_H
#define APPS_FACTORY_LOOP_ISSUE_SRC_LOOPGITHUB_GET_H

#include <stdbool.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"

__attribute__((warn_unused_result)) const json_value_t *loopgithub_root(core_arena_t *arena, core_str_t text);
__attribute__((warn_unused_result)) const json_value_t *loopgithub_get(const json_value_t *root, const char *name);
__attribute__((warn_unused_result)) bool loopgithub_text(const json_value_t *root, const char *name, core_str_t *text);

#endif
