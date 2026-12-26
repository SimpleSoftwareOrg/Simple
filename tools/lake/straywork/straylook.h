#ifndef TOOLS_LAKE_STRAYWORK_STRAYLOOK_H
#define TOOLS_LAKE_STRAYWORK_STRAYLOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/hwmeter/hwread.h"
#include "tools/lake/straywork/straylist.h"

enum { STRAYLOOK_PROCESSES_MAX = 32768, STRAYLOOK_STRAYS_MAX = 512, STRAYLOOK_GROUP_BYTES = 200, STRAYLOOK_TURNS = 16 };

typedef enum { STRAYLOOK_NEW = 0, STRAYLOOK_OLD = 3, STRAYLOOK_STRAY } straylook_mark;

typedef struct straylook_row {
    uint32_t process;
    uint32_t name;
    uint64_t start;
    uint64_t ticks;
    uint64_t look;
    uint64_t peak_kib;
    int64_t first_ms;
    int64_t last_ms;
    uint32_t group_bytes;
    char group[STRAYLOOK_GROUP_BYTES];
} straylook_row;

typedef struct straylook_set {
    uint32_t count;
    uint32_t process[STRAYLOOK_PROCESSES_MAX];
    uint32_t mark[STRAYLOOK_PROCESSES_MAX];
} straylook_set;

typedef struct straylook_result {
    uint64_t all_ticks;
    uint64_t stray_ticks;
    uint32_t begun;
    uint32_t running;
} straylook_result;

typedef struct straylook {
    const straylist *list;
    bool (*processes)(void *ctx, uint32_t *into, uint32_t capacity, uint32_t *count);
    void *processes_ctx;
    void (*ended)(void *ctx, const straylook_row *row);
    void *ended_ctx;
    hwread reader;
    uint64_t looks;
    uint64_t blind;
    int64_t looked_ms;
    uint64_t all_ticks;
    uint32_t last;
    uint32_t running;
    straylook_set sets[2];
    straylook_row row[STRAYLOOK_STRAYS_MAX];
} straylook;

bool straylook_take(straylook *look, int64_t now_ms, straylook_result *result);
void straylook_end(straylook *look);

#endif
