#ifndef APPS_FACTORY_PANELS_LOG_LOG_H
#define APPS_FACTORY_PANELS_LOG_LOG_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/panels/parts/parts.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum { LOG_PARTS = 1 + PARTS_HEAD + 3 + 1 + 1 };

bool log_lines(const log_facts *facts, viewlog_text *lines);
uint32_t log_draw(panels_pen *pen, const void *facts);

#endif
