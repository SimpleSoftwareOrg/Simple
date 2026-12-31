#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_ROOM_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_ROOM_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/clubd_page_blocks_desk.h"

enum { CLUBD_PAGE_ROOM_MOST = 26300000 };

typedef struct clubd_page_room {
    clubd_blocks_desk blocks;
    clubd_page_desk first;
    clubd_plan_desk plan;
    pageblocks_rules rules;
    clubd_screens_room screens;
} clubd_page_room;

extern const root_club_page clubd_room_page;
extern const root_club_page clubd_room_blocks_page;

__attribute__((warn_unused_result)) bool clubd_page_room_check(void *room, char *problem, uint32_t capacity);
__attribute__((warn_unused_result)) bool clubd_page_room_under_way(void *room);

#endif
