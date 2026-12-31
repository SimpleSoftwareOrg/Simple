#ifndef LIB_IO_REQTIME_REQTIME_H
#define LIB_IO_REQTIME_REQTIME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/reqtime/row/timelife.h"
#include "lib/io/reqtime/row/timerow.h"
#include "lib/io/reqtime/row/timetap.h"
#include "lib/io/reqtime/sums/timesums.h"

enum {
    REQTIME_ROWS = 256,
    REQTIME_FLUSH_ROWS = 128,
    REQTIME_LINES = 5,
    REQTIME_CONNS = 24,
    REQTIME_ENTRIES = 16,
    REQTIME_LEAD_BYTES = 24,
    REQTIME_TAIL_BYTES = 96,
    REQTIME_DAYS_MOST = 60,
    REQTIME_REMOVES_MOST = 16,
    REQTIME_READ_ROWS = 256,
    REQTIME_SLOW_TURN_US = 100000,
    REQTIME_FLUSH_US = 10000000,
    REQTIME_TAPS_SHARE = 8,
    REQTIME_DAY_BYTES = 32 * 1024 * 1024,
    REQTIME_FOLDER_BYTES = 128 * 1024 * 1024
};

typedef enum { REQTIME_OWN = 0, REQTIME_SYNC, REQTIME_OUTSIDE, REQTIME_STILL, REQTIME_CLASSES } reqtime_class;

typedef enum { REQTIME_KEPT = 0, REQTIME_DAY_FULL, REQTIME_FOLDER_FULL, REQTIME_NOT_WRITTEN } reqtime_kept;

typedef struct reqtime_mark {
    uint64_t at_us;
    uint64_t spent_us[REQTIME_CLASSES];
    uint32_t entered[REQTIME_CLASSES];
    uint64_t written;
} reqtime_mark;

typedef struct reqtime_book {
    posix_clock_t *clock;
    reqtime_mark sums;
    reqtime_class now_in;
    uint32_t reserved;
} reqtime_book;

typedef struct reqtime_limits {
    uint64_t day_bytes;
    uint64_t folder_bytes;
} reqtime_limits;

typedef struct reqtime_folder {
    uint64_t bytes;
    uint64_t today_bytes;
    uint32_t files;
    uint32_t old_count;
    int32_t old_days[REQTIME_REMOVES_MOST];
    uint64_t old_bytes[REQTIME_REMOVES_MOST];
    bool today_taken;
    uint8_t reserved[7];
} reqtime_folder;

typedef struct reqtime_store {
    posix_fs_t *files;
    reqtime_limits limits;
    reqtime_folder folder;
    int64_t day;
    uint32_t held;
    uint32_t lost;
    uint32_t writes;
    bool looked;
    bool day_full;
    uint8_t reserved[2];
    ports_kfs_dirent_t entries[REQTIME_ENTRIES];
    timerow rows[REQTIME_ROWS];
} reqtime_store;

typedef struct reqtime_tail {
    uint32_t len;
    char bytes[REQTIME_TAIL_BYTES];
} reqtime_tail;

typedef struct reqtime_say {
    uint32_t candidates;
    uint32_t at;
    uint8_t phase;
    uint8_t reserved[3];
} reqtime_say;

typedef struct reqtime_conn {
    reqtime_mark whole;
    reqtime_mark begun;
    reqtime_mark first;
    uint64_t last_us;
    uint64_t last_still_us;
    uint64_t wanted;
    int64_t number;
    uint32_t bytes_in;
    uint32_t bytes_out;
    uint32_t unseen_us;
    uint16_t status;
    uint8_t lead_bytes;
    bool used;
    bool answered;
    bool failed;
    uint8_t ahead_phase;
    uint8_t ahead_spaces;
    uint8_t reserved[4];
    reqtime_say say;
    char lead[REQTIME_LEAD_BYTES];
    reqtime_tail tail;
    uint32_t reserved_tail;
    timerow named;
} reqtime_conn;

struct reqtime;

typedef struct reqtime_line {
    struct reqtime *times;
    uint64_t looked_us;
    timerow_kind kind;
    reqtime_class was;
    reqtime_conn conns[REQTIME_CONNS];
} reqtime_line;

typedef struct reqtime_turn {
    reqtime_mark began;
    reqtime_mark part;
    uint64_t longest_us;
    uint8_t longest;
    uint8_t reserved[7];
} reqtime_turn;

typedef struct reqtime_follow {
    timesums sums;
    int64_t days[TIMESUMS_DAYS];
    uint64_t taken[TIMESUMS_DAYS];
    uint32_t taps[TIMESUMS_DAYS];
    int64_t day;
    int64_t last;
    uint32_t found_taps;
    bool behind;
    bool known;
    uint8_t failing;
    uint8_t unread;
    timerow row;
    timelife life;
    timetap tap;
    unsigned char bytes[REQTIME_READ_ROWS * TIMEROW_BYTES];
} reqtime_follow;

typedef struct reqtime {
    reqtime_book book;
    reqtime_turn turn;
    uint64_t began_us;
    uint64_t flushed_us;
    int64_t numbered;
    reqtime_store store;
    reqtime_line lines[REQTIME_LINES];
    uint32_t line_count;
    uint32_t reserved;
    reqtime_follow follow;
} reqtime;

typedef struct reqtime_config {
    posix_clock_t *clock;
    posix_fs_t *files;
    reqtime_limits limits;
} reqtime_config;

__attribute__((warn_unused_result)) bool reqtime_init(reqtime *times, const reqtime_config *config);

__attribute__((warn_unused_result)) reqtime_mark reqtime_look(reqtime_book *book);
__attribute__((warn_unused_result)) reqtime_class reqtime_enter(reqtime_book *book, reqtime_class entered);
void reqtime_leave(reqtime_book *book, reqtime_class back);

__attribute__((warn_unused_result)) reqtime_line *reqtime_listen(reqtime *times, timerow_kind kind);
void reqtime_nobody(reqtime_line *line);
void reqtime_accepted(reqtime_line *line, uint32_t conn);
void reqtime_taken(reqtime_line *line, uint32_t conn, core_str_t bytes);
void reqtime_sending(reqtime_line *line, uint32_t conn, core_str_t bytes);
void reqtime_sent(reqtime_line *line, uint32_t conn, core_str_t bytes);
void reqtime_closing(reqtime_line *line, uint32_t conn);
void reqtime_waiting(reqtime_line *line);
void reqtime_waited(reqtime_line *line);
void reqtime_begun(reqtime_line *line, uint32_t conn, const reqtime_mark *begun);
void reqtime_begins(reqtime_line *line, uint32_t conn);
void reqtime_named(reqtime_line *line, uint32_t conn, core_str_t name);
__attribute__((warn_unused_result)) int64_t reqtime_number(const reqtime_line *line, uint32_t conn);
void reqtime_tap(reqtime_line *line, const timetap *tap);

void reqtime_turn_begin(reqtime *times);
void reqtime_turn_part(reqtime *times, uint8_t part);
void reqtime_turn_end(reqtime *times, core_str_t longest);
__attribute__((warn_unused_result)) bool reqtime_flush_due(const reqtime *times);
__attribute__((warn_unused_result)) reqtime_kept reqtime_flush(reqtime *times);

__attribute__((warn_unused_result)) bool reqtime_nobody_waits(const reqtime *times);
void reqtime_live(reqtime *times, timelife *life);
void reqtime_catch_up(reqtime *times);
__attribute__((warn_unused_result)) bool reqtime_sums_known(const reqtime *times);
__attribute__((warn_unused_result)) uint8_t reqtime_days_unread(const reqtime *times);
__attribute__((warn_unused_result)) bool reqtime_unread_name(const reqtime *times, core_buf_t *name);

#endif
