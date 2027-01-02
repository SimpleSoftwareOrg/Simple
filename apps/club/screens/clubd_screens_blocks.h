#ifndef APPS_CLUB_SCREENS_CLUBD_SCREENS_BLOCKS_H
#define APPS_CLUB_SCREENS_CLUBD_SCREENS_BLOCKS_H

#include <stdbool.h>

#include "apps/club/screens/clubd_screens.h"
#include "lib/base/core/buf.h"
#include "lib/view/screenfile/screenfile.h"

__attribute__((warn_unused_result)) uint8_t clubd_screens_page_places(const pageaddress_row *row);
__attribute__((warn_unused_result)) bool clubd_screens_blocks_there(const screenfile_desk *desk, const screenfile_page *page,
                                                                    const clubd_screens_change *change);
__attribute__((warn_unused_result)) bool clubd_screens_block_placed(const screenfile_desk *desk, const clubd_screens_change *change);
__attribute__((warn_unused_result)) bool clubd_screens_may_leave(const screenfile_desk *desk, const clubd_screens_change *change, core_buf_t *why);

#endif
