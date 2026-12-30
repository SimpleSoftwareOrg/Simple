#ifndef APPS_CLUB_HOST_CLUB_ROOMS_H
#define APPS_CLUB_HOST_CLUB_ROOMS_H

#include "lib/drv/rootload/rootload.h"

enum { CLUB_ROOMS = 2 };

extern const evseat_room club_rooms[CLUB_ROOMS];
extern const rootload_host club_host_rooms;

#endif
