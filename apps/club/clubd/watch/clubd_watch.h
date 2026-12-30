#ifndef APPS_CLUB_CLUBD_WATCH_CLUBD_WATCH_H
#define APPS_CLUB_CLUBD_WATCH_CLUBD_WATCH_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/clubd/watchrules/watchrules.h"
#include "lib/drv/rootsetup/rootwatch.h"

enum { CLUBD_WATCH_TABLES = 256, CLUBD_WATCH_PIECE_BYTES = 262144, CLUBD_WATCH_ROUND_S = 3600 };

typedef struct clubd_watch_rooms {
    watchrules_table tables[CLUBD_WATCH_TABLES];
    watchrules_table groups[CLUBD_WATCH_TABLES];
    uint32_t used[CLUBD_WATCH_TABLES];
    uint32_t places[CLUBD_WATCH_TABLES];
    char names[CLUBD_WATCH_TABLES][NOTIFY_WATCH_SUBJECT_MAX];
    int64_t began_us;
    int64_t counted_us;
    uint32_t next;
    uint32_t count;
    uint32_t group_count;
} clubd_watch_rooms;

extern const root_watch_plan clubd_watch_plan;

void clubd_watch_piece(const evhost *host, int64_t now_us);
__attribute__((warn_unused_result)) const clubd_watch_rooms *clubd_watch_rooms_of(void);
void clubd_watch_figures(const timesums *sums, bool sums_known, int64_t now_us, watchrules_figures *figures);

#endif
