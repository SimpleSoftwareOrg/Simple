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

typedef struct clubd_watch_seen {
    const timesums *sums;
    const clubd_watch_rooms *rooms;
    int64_t now_us;
    bool sums_known;
    uint8_t reserved[7];
} clubd_watch_seen;

extern const root_watch_plan clubd_watch_plan;

void clubd_watch_piece(void *room, const evhost *host, int64_t now_us);
void clubd_watch_figures(const clubd_watch_seen *seen, watchrules_figures *figures);

#endif
