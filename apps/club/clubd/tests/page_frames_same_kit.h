#ifndef APPS_CLUB_CLUBD_TESTS_PAGE_FRAMES_SAME_KIT_H
#define APPS_CLUB_CLUBD_TESTS_PAGE_FRAMES_SAME_KIT_H

#include <stdbool.h>
#include <stdint.h>

enum { SAME_KIT_SETS = 2, SAME_KIT_ARTICLES = 2 };

extern uint32_t page_frames_same_articles[SAME_KIT_ARTICLES];

__attribute__((warn_unused_result)) bool page_frames_same_club(uint32_t set);

#endif
