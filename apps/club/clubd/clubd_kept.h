#ifndef APPS_CLUB_CLUBD_CLUBD_KEPT_H
#define APPS_CLUB_CLUBD_CLUBD_KEPT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/blobs/blobs.h"

enum { CLUBD_PAGE_BYTES = 1508, CLUBD_SCRIPT_BYTES = 7823 };

__attribute__((warn_unused_result)) bool clubd_kept_wanted(const void *state, uint32_t row, blobs_wanted *wanted);

#endif
