#ifndef APPS_FACTORY_PANELS_NEWS_NEWS_H
#define APPS_FACTORY_PANELS_NEWS_NEWS_H

#include <stdint.h>

#include "apps/factory/panels/parts/parts.h"

enum { NEWS_PARTS = 1 + PARTS_HEAD + PARTS_LIST };

uint32_t news_draw(panels_pen *pen, const void *facts);

#endif
