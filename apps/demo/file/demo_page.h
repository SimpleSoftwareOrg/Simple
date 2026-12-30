#ifndef APPS_DEMO_FILE_DEMO_PAGE_H
#define APPS_DEMO_FILE_DEMO_PAGE_H

#include <stdbool.h>

#include "lib/drv/root/root.h"

typedef struct demo_page_room {
    bool taken;
} demo_page_room;

extern const root_club_page demo_page;

#endif
