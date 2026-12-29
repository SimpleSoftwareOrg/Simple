#ifndef TOOLS_FILL_FILL_H
#define TOOLS_FILL_FILL_H

#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/clubd_replay.h"
#include "lib/rt/evplan/evplan.h"

enum { FILL_OK = 0, FILL_FAILED = 1, FILL_USAGE = 2, FILL_OVER = 3, FILL_OVER_PERCENT = 80 };

typedef enum fill_kind { FILL_PLACES = 1, FILL_NUMBER, FILL_LOST, FILL_COUNTED } fill_kind;

typedef uint32_t (*fill_count)(const void *state);

typedef struct fill_table {
    const char *system;
    const char *state;
    const char *table;
    uint32_t state_bytes;
    uint32_t start;
    uint32_t entry_bytes;
    uint32_t room;
    fill_kind kind;
    fill_count count;
} fill_table;

typedef struct fill_list {
    const fill_table *tables;
    size_t count;
} fill_list;

extern const fill_list fill_venue;
extern const fill_list fill_money;
extern const fill_list fill_trade;
extern const fill_list fill_posting;
extern const fill_list fill_house;
extern const fill_list fill_others;

__attribute__((warn_unused_result)) uint32_t fill_places(const fill_table *table);
__attribute__((warn_unused_result)) uint32_t fill_used(const fill_table *table, const void *state);
__attribute__((warn_unused_result)) uint32_t fill_percent(const fill_table *table, uint32_t used);
__attribute__((warn_unused_result)) int32_t fill_say(const evplan *plan, clubd_status_sink sink);
__attribute__((warn_unused_result)) int32_t fill_print(ports_kfs_t files, clubd_status_sink sink, evreplay_report *report);

#endif
