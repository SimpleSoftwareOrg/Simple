#ifndef TOOLS_FILL_FILL_H
#define TOOLS_FILL_FILL_H

#include <stdint.h>

#include "apps/club/clubd/clubd_replay.h"
#include "lib/rt/evplan/evplan.h"
#include "tools/fill/fill_tables.h"

enum { FILL_OK = 0, FILL_FAILED = 1, FILL_OVER = 3, FILL_OVER_PERCENT = 80 };

__attribute__((warn_unused_result)) int32_t fill_say(const evplan *plan, clubd_status_sink sink);
__attribute__((warn_unused_result)) int32_t fill_print(ports_kfs_t files, clubd_status_sink sink, evreplay_report *report);

#endif
