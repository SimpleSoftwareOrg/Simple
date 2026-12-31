#ifndef APPS_DEMO_HOST_DEMO_ROOMS_H
#define APPS_DEMO_HOST_DEMO_ROOMS_H

#include "lib/drv/rootload/rootload.h"
#include "lib/rt/evhost/seat/evseat.h"

enum { DEMO_ROOMS = 2 };

extern const evseat_room demo_rooms[DEMO_ROOMS];
extern const rootload_pages demo_room_pages[DEMO_ROOMS];
extern const rootload_pages demo_page_rooms[DEMO_ROOMS];

#endif
