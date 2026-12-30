#ifndef LIB_DRV_REQTIME_REQTIME_H
#define LIB_DRV_REQTIME_REQTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/reqtime/row/timerow.h"
#include "lib/io/posix_listen/posix_listen.h"

enum {
    REQTIME_ROWS = 256,
    REQTIME_LINES = 5,
    REQTIME_ENTRIES = 16,
    REQTIME_LEAD_BYTES = 24,
    REQTIME_SLOW_TURN_US = 100000,
    REQTIME_FLUSH_US = 10000000,
    REQTIME_DAY_BYTES = 32 * 1024 * 1024,
    REQTIME_FOLDER_BYTES = 128 * 1024 * 1024
};

typedef struct reqtime_clock {
    void *context;
    uint64_t (*now_us)(void *context);
} reqtime_clock;

typedef enum { REQTIME_OWN = 0, REQTIME_SYNC, REQTIME_OUTSIDE, REQTIME_STILL, REQTIME_CLASSES } reqtime_class;

typedef struct reqtime_mark {
    uint64_t at_us;
    uint64_t spent_us[REQTIME_CLASSES];
    uint32_t entered[REQTIME_CLASSES];
    uint64_t written;
} reqtime_mark;

typedef struct reqtime_book {
    reqtime_clock clock;
    reqtime_mark sums;
    reqtime_class now_in;
    uint32_t reserved;
} reqtime_book;

typedef struct reqtime_limits {
    uint64_t day_bytes;
    uint64_t folder_bytes;
} reqtime_limits;

typedef struct reqtime_store {
    ports_kfs_t files;
    reqtime_limits limits;
    uint64_t today_bytes;
    uint64_t folder_bytes;
    int64_t day;
    uint32_t held;
    uint32_t lost;
    uint32_t writes;
    bool looked;
    bool refused;
    uint8_t reserved[2];
    ports_kfs_dirent_t entries[REQTIME_ENTRIES];
    timerow rows[REQTIME_ROWS];
} reqtime_store;

typedef struct reqtime_conn {
    reqtime_mark whole;
    reqtime_mark begun;
    reqtime_mark first;
    uint64_t last_us;
    uint64_t wanted;
    uint32_t bytes_in;
    uint32_t bytes_out;
    uint32_t unseen_us;
    uint16_t status;
    uint8_t lead_bytes;
    bool used;
    bool answered;
    bool failed;
    uint8_t reserved[6];
    char lead[REQTIME_LEAD_BYTES];
    timerow named;
} reqtime_conn;

struct reqtime;

typedef struct reqtime_namer {
    void *context;
    void (*name)(void *context, uint32_t handle, uint16_t status);
} reqtime_namer;

typedef struct reqtime_line {
    struct reqtime *times;
    plis_t *listener;
    reqtime_namer namer;
    uint64_t looked_us;
    timerow_kind kind;
    reqtime_class was;
    reqtime_conn conns[PLIS_ROOM_CONN];
} reqtime_line;

typedef struct reqtime_turn {
    reqtime_mark began;
    reqtime_mark part;
    uint64_t longest_us;
    core_str_t longest;
} reqtime_turn;

typedef struct reqtime {
    reqtime_book book;
    ports_wall_t wall;
    reqtime_turn turn;
    uint64_t flushed_us;
    reqtime_store store;
    reqtime_line lines[REQTIME_LINES];
    uint32_t line_count;
    uint32_t reserved;
} reqtime;

typedef struct reqtime_config {
    reqtime_clock clock;
    ports_wall_t wall;
    ports_kfs_t files;
    reqtime_limits limits;
} reqtime_config;

__attribute__((warn_unused_result)) bool reqtime_init(reqtime *times, const reqtime_config *config);

__attribute__((warn_unused_result)) reqtime_mark reqtime_look(reqtime_book *book);
__attribute__((warn_unused_result)) reqtime_class reqtime_enter(reqtime_book *book, reqtime_class entered);
void reqtime_leave(reqtime_book *book, reqtime_class back);

__attribute__((warn_unused_result)) reqtime_line *reqtime_listen(reqtime *times, plis_t *listener, timerow_kind kind);
void reqtime_ask_name(reqtime_line *line, const reqtime_namer *namer);
void reqtime_unlisten(reqtime *times);
void reqtime_begun(reqtime_line *line, uint32_t handle, const reqtime_mark *begun);
void reqtime_named(reqtime_line *line, uint32_t handle, core_str_t name);

void reqtime_turn_begin(reqtime *times);
void reqtime_turn_part(reqtime *times, core_str_t name);
void reqtime_turn_end(reqtime *times, core_str_t name);
__attribute__((warn_unused_result)) bool reqtime_flush_due(const reqtime *times);
__attribute__((warn_unused_result)) bool reqtime_flush(reqtime *times);

#endif
