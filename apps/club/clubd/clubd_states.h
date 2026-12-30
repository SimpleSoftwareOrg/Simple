#ifndef APPS_CLUB_CLUBD_CLUBD_STATES_H
#define APPS_CLUB_CLUBD_CLUBD_STATES_H

#include <stdint.h>

#include "apps/club/clubd/clubd_replay.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evreplay/evreplay.h"

extern const char clubd_states_usage[];

__attribute__((warn_unused_result)) int32_t clubd_states_say(const evplan *plan, clubd_status_sink sink);
__attribute__((warn_unused_result)) int32_t clubd_states_print(ports_kfs_t files, clubd_status_sink sink, evreplay_report *report);

#endif
