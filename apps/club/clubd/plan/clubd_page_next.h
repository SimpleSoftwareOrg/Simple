#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_NEXT_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_NEXT_H

#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_ways.h"
#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/view/may/may.h"
#include "lib/view/pageaddress/pageaddress.h"
#include "lib/view/pageblocks/pageblocks.h"

enum { CLUBD_PAGE_NEXT_BYTES = 48 };

typedef struct clubd_page_next_room {
    char text[PAGEBLOCKS_NEXT][CLUBD_PAGE_NEXT_BYTES];
} clubd_page_next_room;

typedef struct clubd_page_next_ask {
    clubd_plan_desk *desk;
    const root_page_ports *ports;
    const may_asking *asking;
    const pageaddress *address;
    clubd_page_night_ask night;
} clubd_page_next_ask;

void clubd_page_next(const clubd_page_next_ask *asked, pageblocks_plan *plan, clubd_page_next_room *room);

#endif
