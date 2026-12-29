#ifndef APPS_FACTORY_PANELS_AGENTS_AGENTS_H
#define APPS_FACTORY_PANELS_AGENTS_AGENTS_H

#include <stdint.h>

#include "apps/factory/panels/parts/parts.h"

enum { AGENTS_PARTS = 1 + PARTS_HEAD + 1 + PARTS_LIST };

__attribute__((warn_unused_result)) uint32_t agents_draw(panels_pen *pen, const void *facts);

#endif
