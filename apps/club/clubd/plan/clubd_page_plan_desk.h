#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_PLAN_DESK_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_PLAN_DESK_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/plan/clubd_page_blocks_plan.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_store.h"
#include "apps/club/clubd/plan/clubd_page_ways.h"
#include "apps/club/screens/clubd_screens_room.h"
#include "lib/view/words/words.h"

enum { CLUBD_PLAN_NOTES = 1 + CLUBD_BLOCKS_NOTES, CLUBD_PLAN_CLOSED = 10, CLUBD_PLAN_BACK_BYTES = 32 };

typedef struct clubd_plan_now {
    clubd_blocks_room blocks;
    clubd_plan_marks marks;
    blockpage_entry entries[BLOCKPAGE_ENTRIES];
    blockpage_link links[ROOT_PAGE_LINKS + CLUBD_STORE_LINKS];
    clubd_store_room store;
    blockpage_note notes[CLUBD_PLAN_NOTES];
    char title[CLUBD_PAGE_TITLE_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    char night[WORDS_DATE_BYTES];
    char month[WORDS_MONTH_BYTES + 1];
    char owners[BLOCKPAGE_OWNERS_BYTES];
    uint8_t page_state;
} clubd_plan_now;

struct clubd_plan_desk {
    clubd_screens_room *screens;
    pageblocks_rules *rules;
    const clubd_pages *pages;
    const screenbook_book *book;
    const char *closed[CLUBD_PLAN_CLOSED];
    clubd_plan_now now;
    char back[CLUBD_PLAN_BACK_BYTES];
    clubd_pages tried;
    bool off_costs;
};

void clubd_plan_open(clubd_plan_desk *desk, pageblocks_rules *rules, clubd_screens_room *screens);

#endif
