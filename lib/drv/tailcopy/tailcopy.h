#ifndef LIB_DRV_TAILCOPY_TAILCOPY_H
#define LIB_DRV_TAILCOPY_TAILCOPY_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/listframe/listframe.h"

enum {
    TAILCOPY_FILES = 128, TAILCOPY_SETS = 8, TAILCOPY_MACHINES = 8, TAILCOPY_COPIES = 256,
    TAILCOPY_DROPS = 4096, TAILCOPY_RING = 512, TAILCOPY_NAME_MOST = 240, TAILCOPY_SET_MOST = 16,
    TAILCOPY_RATE = 8388608, TAILCOPY_BURST = 838860, TAILCOPY_AHEAD = 1048576,
    TAILCOPY_HASH_TURN = 2097152, TAILCOPY_WORK_BYTES = 65536, TAILCOPY_HASH_STATE = 128
};

enum {
    TAILCOPY_LOOK_MS = 1000, TAILCOPY_SYNC_MS = 1000, TAILCOPY_ASK_MS = 1000,
    TAILCOPY_QUIET_MS = 5000, TAILCOPY_LATE_MS = 10000, TAILCOPY_FULL_MS = 10000,
    TAILCOPY_ASKED_MS = 2000, TAILCOPY_DROP_AGAIN_MS = 5000, TAILCOPY_DROP_ALL_MS = 600000,
    TAILCOPY_KEEP_MS = 3600000
};

typedef enum tailcopy_rc {
    TAILCOPY_OK = 0, TAILCOPY_ARGUMENT, TAILCOPY_NO_SUCH, TAILCOPY_FULL,
    TAILCOPY_DROPPED, TAILCOPY_FOLDER_INSIDE, TAILCOPY_DAMAGED, TAILCOPY_DISK
} tailcopy_rc;

typedef enum tailcopy_where {
    TAILCOPY_NOWHERE = 0, TAILCOPY_MACHINE = 1, TAILCOPY_OTHER_DISK = 2, TAILCOPY_FOLDER = 3
} tailcopy_where;

typedef enum tailcopy_says {
    TAILCOPY_SAYS_LATE = 1, TAILCOPY_SAYS_IN_TIME, TAILCOPY_SAYS_ANEW, TAILCOPY_SAYS_CLOSED,
    TAILCOPY_SAYS_DIFFERS, TAILCOPY_SAYS_DROP_WAITS, TAILCOPY_SAYS_DROPPED
} tailcopy_says;

typedef enum tailcopy_step {
    TAILCOPY_NO_FILE = 0, TAILCOPY_ASKS, TAILCOPY_HASHES, TAILCOPY_CHECKS, TAILCOPY_GROWS, TAILCOPY_DONE
} tailcopy_step;

typedef enum tailcopy_drop_state {
    TAILCOPY_NO_DROP = 0, TAILCOPY_DROP_OPEN = 1, TAILCOPY_DROP_ENDED = 2
} tailcopy_drop_state;

typedef struct tailcopy_spot {
    core_str_t path;
    int32_t folder;
} tailcopy_spot;

typedef struct tailcopy_mark {
    uint64_t size;
    uint64_t number;
    uint64_t device;
    bool plain;
} tailcopy_mark;

typedef struct tailcopy_piece {
    uint64_t place;
    unsigned char *bytes;
    uint32_t count;
} tailcopy_piece;

typedef struct tailcopy_sys {
    int64_t (*see)(void *context, const tailcopy_spot *spot, tailcopy_mark *mark);
    int64_t (*read)(void *context, const tailcopy_spot *spot, const tailcopy_piece *piece);
    int64_t (*append)(void *context, const tailcopy_spot *spot, const tailcopy_piece *piece);
    int64_t (*sync)(void *context, const tailcopy_spot *spot, bool fresh);
    int64_t (*remove)(void *context, const tailcopy_spot *spot);
    int64_t (*newest)(void *context, const tailcopy_spot *spot, uint32_t found[2]);
    int64_t (*inside)(void *context, int32_t inner, int32_t outer);
} tailcopy_sys;

extern const tailcopy_sys tailcopy_sys_libc;

typedef struct tailcopy_set {
    core_str_t name;
    int32_t folder;
} tailcopy_set;

typedef struct tailcopy_ops {
    bool (*send)(void *context, uint32_t machine, const unsigned char *frame, uint32_t length);
    void (*tell)(void *context, tailcopy_says what, core_str_t name, uint32_t machine);
} tailcopy_ops;

typedef struct tailcopy_config {
    void *context;
    const tailcopy_ops *ops;
    const tailcopy_sys *sys;
    void *sys_context;
    const tailcopy_set *sets;
    ports_kfs_t book;
    uint32_t set_count;
    uint32_t machine;
    uint32_t machines;
    int32_t copies;
    bool one_disk;
} tailcopy_config;

typedef struct tailcopy_file {
    char name[TAILCOPY_NAME_MOST];
    uint32_t length;
    uint32_t path_at;
    uint32_t set;
    uint32_t generation;
    tailcopy_mark mark;
    uint64_t sent;
    uint64_t safe;
    uint64_t check;
    uint64_t look_ms;
    uint64_t ask_ms;
    uint64_t heard_ms;
    uint64_t wait_ms;
    uint64_t behind_place;
    uint64_t behind_ms;
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
    tailcopy_step step;
    bool closing;
    bool late;
    bool absent;
} tailcopy_file;

typedef struct tailcopy_copy {
    char name[TAILCOPY_NAME_MOST];
    uint32_t length;
    uint32_t generation;
    uint32_t older;
    uint64_t older_bytes;
    uint64_t bytes;
    uint64_t synced;
    uint64_t dirty_ms;
    uint64_t asked_ms;
    uint64_t used;
    bool fresh;
} tailcopy_copy;

typedef struct tailcopy_drop_row {
    uint32_t check;
    uint32_t waits;
    uint8_t state;
    uint8_t owner;
    uint8_t here;
    uint8_t length;
    uint32_t spare;
    char name[TAILCOPY_NAME_MOST];
} tailcopy_drop_row;

_Static_assert(sizeof(tailcopy_drop_row) == 256, "a row of the drops is 256 bytes");

typedef struct tailcopy_drop_time {
    uint64_t since_ms;
    uint64_t said_ms;
    uint64_t all_ms;
    uint64_t retry_ms;
    uint32_t told;
    uint32_t from;
    bool said;
} tailcopy_drop_time;

typedef struct tailcopy_hash {
    _Alignas(8) unsigned char state[TAILCOPY_HASH_STATE];
    unsigned char wanted[LISTFRAME_DIGEST_BYTES];
    uint64_t place;
    uint64_t until;
    uint32_t index;
    uint32_t generation;
    uint32_t machine;
    bool runs;
} tailcopy_hash;

typedef struct tailcopy_ring {
    unsigned char bytes[TAILCOPY_RING][LISTFRAME_MOST_BYTES];
    uint32_t length[TAILCOPY_RING];
    uint32_t first;
    uint32_t count;
} tailcopy_ring;

typedef struct tailcopy_reading {
    uint64_t bytes;
    uint64_t whole;
    uint32_t generation;
} tailcopy_reading;

typedef struct tailcopy_state {
    uint64_t size;
    uint64_t safe;
    uint32_t generation;
    tailcopy_step step;
    bool late;
    bool absent;
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
} tailcopy_state;

typedef struct tailcopy_pair {
    uint32_t from;
    uint32_t into;
} tailcopy_pair;

typedef struct tailcopy {
    tailcopy_config config;
    tailcopy_set sets[TAILCOPY_SETS];
    char set_names[TAILCOPY_SETS][TAILCOPY_SET_MOST];
    tailcopy_file files[TAILCOPY_FILES];
    tailcopy_copy copies[TAILCOPY_COPIES];
    tailcopy_drop_row drops[TAILCOPY_DROPS];
    tailcopy_drop_time times[TAILCOPY_DROPS];
    uint32_t greeted[LISTFRAME_MACHINES + 1];
    tailcopy_hash own_hash;
    tailcopy_hash copy_hash;
    tailcopy_ring ring;
    listframe parsed;
    uint64_t turn_ms;
    uint64_t allowance;
    uint64_t unsent;
    uint32_t into;
    uint32_t connected;
    uint32_t next_file;
    uint32_t records;
    uint32_t drop_end;
    uint32_t frames;
    uint32_t sent_turn;
    bool in_turn;
    tailcopy_where where;
    unsigned char work[TAILCOPY_WORK_BYTES];
    unsigned char frame[LISTFRAME_MOST_BYTES];
} tailcopy;

__attribute__((warn_unused_result)) tailcopy_rc tailcopy_init(tailcopy *copy, const tailcopy_config *config, uint64_t now_ms);
__attribute__((warn_unused_result)) core_str_t tailcopy_name(const tailcopy *copy, char room[TAILCOPY_NAME_MOST], uint32_t set, core_str_t path);
__attribute__((warn_unused_result)) tailcopy_rc tailcopy_follow(tailcopy *copy, uint32_t set, core_str_t path);
__attribute__((warn_unused_result)) tailcopy_rc tailcopy_close(tailcopy *copy, core_str_t name);
__attribute__((warn_unused_result)) tailcopy_rc tailcopy_leave(tailcopy *copy, core_str_t name);
__attribute__((warn_unused_result)) tailcopy_rc tailcopy_state_of(const tailcopy *copy, core_str_t name, tailcopy_state *state);
__attribute__((warn_unused_result)) tailcopy_rc tailcopy_into(tailcopy *copy, uint32_t machine);
__attribute__((warn_unused_result)) tailcopy_where tailcopy_place(const tailcopy *copy);
void tailcopy_connected(tailcopy *copy, uint32_t machine);
void tailcopy_lost(tailcopy *copy, uint32_t machine);
void tailcopy_machines(tailcopy *copy, uint32_t machines);
void tailcopy_frame(tailcopy *copy, uint32_t machine, const listframe *frame, uint64_t now_ms);
__attribute__((warn_unused_result)) uint32_t tailcopy_turn(tailcopy *copy, uint64_t now_ms, uint32_t frames);
__attribute__((warn_unused_result)) tailcopy_rc tailcopy_whole(tailcopy *copy, core_str_t name, tailcopy_reading *reading);
__attribute__((warn_unused_result)) uint64_t tailcopy_behind(const tailcopy *copy, uint32_t set);
__attribute__((warn_unused_result)) tailcopy_rc tailcopy_drop(tailcopy *copy, core_str_t name, uint64_t now_ms);
__attribute__((warn_unused_result)) uint32_t tailcopy_open_drops(const tailcopy *copy, uint32_t set, const tailcopy_pair *pair);

#endif
