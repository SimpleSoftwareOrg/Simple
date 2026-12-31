#ifndef APPS_CLUB_CLUBD_LIVE_CLUBD_PAGE_LIVE_H
#define APPS_CLUB_CLUBD_LIVE_CLUBD_PAGE_LIVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/pagewatch/clubd_pagewatch.h"
#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/drv/rootsetup/rootline.h"

typedef struct clubd_page_live_from {
    clubd_plan_desk *plan;
    const root_page_ports *ports;
    const root_page_link *links;
    size_t link_count;
    uint64_t off_bits;
    uint64_t press_bits;
} clubd_page_live_from;

typedef struct clubd_page_live {
    clubd_pagewatch watch;
    evfollow follower;
    int64_t now_utc;
    int64_t failed_minute;
    bool begun;
    bool failed;
    uint8_t reserved[6];
    _Alignas(CLUBD_PAGEWATCH_FOLLOW_ALIGN) unsigned char buffer[CLUBD_PAGEWATCH_FOLLOW_BUFFER_BYTES];
} clubd_page_live;

void clubd_page_live_told(clubd_page_live *live);
__attribute__((warn_unused_result)) uint64_t clubd_page_live_mark(clubd_page_live *live, const clubd_page_live_from *from);
__attribute__((warn_unused_result)) pageline_state clubd_page_live_state(clubd_page_live *live, const clubd_page_live_from *from,
                                                                         const root_line_ask *ask);

#endif
