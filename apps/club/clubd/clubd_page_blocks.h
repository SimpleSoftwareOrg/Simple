#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_BLOCKS_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_BLOCKS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootsetup.h"

enum { CLUBD_CLUB_WIDE_BYTES = 1888, CLUBD_BLOCKS_WIDEST = 1440 };

extern const root_club_page clubd_blocks_page;

uint32_t clubd_blocks_reads(void);
bool clubd_blocks_free(void);

#endif
