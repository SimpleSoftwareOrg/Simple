#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_BLOCKS_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_BLOCKS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/press/clubd_press.h"
#include "lib/drv/rootsetup/rootclubpage.h"

enum { CLUBD_CLUB_WIDE_BYTES = 2513, CLUBD_BLOCKS_WIDEST = 1440 };

extern const root_club_page clubd_blocks_page;

__attribute__((warn_unused_result)) uint32_t clubd_blocks_reads(void);
__attribute__((warn_unused_result)) bool clubd_blocks_free(void);
__attribute__((warn_unused_result)) bool clubd_blocks_shelf_full(void);
__attribute__((warn_unused_result)) bool clubd_blocks_check(size_t room, char *problem, uint32_t capacity);
__attribute__((warn_unused_result)) bool clubd_page_press_on(clubd_press_family family);

#endif
