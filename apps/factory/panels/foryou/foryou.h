#ifndef APPS_FACTORY_PANELS_FORYOU_FORYOU_H
#define APPS_FACTORY_PANELS_FORYOU_FORYOU_H

#include <stdint.h>

#include "apps/factory/panels/parts/parts.h"

enum { FORYOU_PARTS = 1 + PARTS_HEAD + PARTS_LIST };

__attribute__((warn_unused_result)) uint32_t foryou_draw(panels_pen *pen, const void *facts);

#endif
