#ifndef APPS_FACTORY_PANELS_CODE_CODE_H
#define APPS_FACTORY_PANELS_CODE_CODE_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/panels/parts/parts.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum { CODE_PARTS = 1 + PARTS_HEAD + 1 + PARTS_PAIR + 1 + 1 + 1 + 1 + 2 * PARTS_BUTTON + 1 };

__attribute__((warn_unused_result)) bool code_lines(const code_facts *facts, viewlog_text *lines);
__attribute__((warn_unused_result)) uint32_t code_draw(panels_pen *pen, const void *facts);

#endif
