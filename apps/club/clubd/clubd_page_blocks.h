#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_BLOCKS_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_BLOCKS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootsetup.h"

enum { CLUBD_CLUB_WIDE_BYTES = 1884, CLUBD_BLOCKS_WIDEST = 1440 };

typedef enum clubd_press_family {
    CLUBD_PRESS_KNOWHOW = 0,
    CLUBD_PRESS_POSTING,
    CLUBD_PRESS_NOTIFICATIONS,
    CLUBD_PRESS_COUNT
} clubd_press_family;

extern const root_club_page clubd_blocks_page;

uint32_t clubd_blocks_reads(void);
bool clubd_blocks_free(void);
bool clubd_page_press_on(clubd_press_family family);

#endif
