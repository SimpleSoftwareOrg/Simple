#ifndef LIB_DRV_BLOBCOPY_BLOBCOPY_H
#define LIB_DRV_BLOBCOPY_BLOBCOPY_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/listframe/listframe.h"

enum {
    BLOBCOPY_LISTS = 4,
    BLOBCOPY_FOLDERS = 8,
    BLOBCOPY_ROWS = 16,
    BLOBCOPY_OPEN = 1024,
    BLOBCOPY_AT_ONCE = 4,
    BLOBCOPY_LARGE_AT_ONCE = 3,
    BLOBCOPY_ASKED = 32,
    BLOBCOPY_WINDOW_BYTES = 65536,
    BLOBCOPY_SMALL_BYTES = 1048576,
    BLOBCOPY_ROOM_MOST = 268435456,
    BLOBCOPY_NO_SIZE = 65535,
    BLOBCOPY_TRIES = 3,
    BLOBCOPY_LISTING = 16
};

enum {
    BLOBCOPY_AGAIN_MS = 500,
    BLOBCOPY_PAUSE_MS = 10000,
    BLOBCOPY_GONE_MS = 60000
};

enum {
    BLOBCOPY_HERE = 0,
    BLOBCOPY_NOBODY = 255
};

typedef enum blobcopy_rc {
    BLOBCOPY_OK = 0,
    BLOBCOPY_ARGUMENT,
    BLOBCOPY_SHORT,
    BLOBCOPY_LATER,
    BLOBCOPY_DISK
} blobcopy_rc;

typedef enum blobcopy_state {
    BLOBCOPY_FREE = 0,
    BLOBCOPY_WAITS,
    BLOBCOPY_GONE,
    BLOBCOPY_MISSING,
    BLOBCOPY_TOO_LARGE
} blobcopy_state;

typedef enum blobcopy_says {
    BLOBCOPY_SAYS_MISSING = 1,
    BLOBCOPY_SAYS_GONE = 2,
    BLOBCOPY_SAYS_DIFFERS = 4,
    BLOBCOPY_SAYS_TOO_LARGE = 8,
    BLOBCOPY_SAYS_DISK = 16
} blobcopy_says;

typedef struct blobcopy_row {
    uint32_t list;
    uint16_t system;
    uint16_t kind;
    uint16_t digest_at;
    uint16_t bytes_at;
    uint16_t folder;
    uint16_t mode;
} blobcopy_row;

typedef struct blobcopy_event {
    const unsigned char *bytes;
    uint64_t place;
    uint64_t number;
    uint32_t length;
    uint32_t list;
    uint32_t cluster;
    uint32_t writer;
    uint16_t system;
    uint16_t kind;
} blobcopy_event;

typedef struct blobcopy_file {
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
    uint64_t place;
    uint64_t number;
    uint64_t bytes;
    uint64_t next_ms;
    uint32_t list;
    uint32_t cluster;
    uint32_t writer;
    uint32_t told;
    uint16_t system;
    uint16_t kind;
    uint16_t folder;
    uint16_t mode;
    blobcopy_state state;
} blobcopy_file;

typedef struct blobcopy_ops {
    bool (*send)(void *context, uint32_t machine, const unsigned char *frame, uint32_t length);
    void (*tell)(void *context, blobcopy_says what, const blobcopy_file *file);
    bool (*made_again)(void *context, uint16_t system, uint16_t kind);
} blobcopy_ops;

typedef struct blobcopy_config {
    void *context;
    const blobcopy_ops *ops;
    const blobcopy_row *rows;
    const ports_kfs_t *folders;
    const uint32_t *lists;
    ports_kfs_t parts;
    unsigned char *room;
    uint32_t row_count;
    uint32_t folder_count;
    uint32_t list_count;
    uint32_t room_bytes;
} blobcopy_config;

typedef struct blobcopy_list {
    uint64_t passed;
    uint64_t above_place;
    uint32_t list;
    uint32_t source;
    uint32_t above;
    bool looked;
} blobcopy_list;

typedef struct blobcopy_transfer {
    uint64_t whole;
    uint64_t have;
    uint64_t asked_ms;
    uint32_t held;
    uint32_t tries;
    uint32_t list;
    uint32_t machine;
    uint16_t folder;
    uint16_t mode;
    bool runs;
    bool due;
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
    unsigned char window[BLOBCOPY_WINDOW_BYTES];
} blobcopy_transfer;

typedef struct blobcopy_asked {
    uint64_t begin;
    uint32_t machine;
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
} blobcopy_asked;

typedef struct blobcopy {
    blobcopy_config config;
    blobcopy_row rows[BLOBCOPY_ROWS];
    ports_kfs_t folders[BLOBCOPY_FOLDERS];
    blobcopy_list lists[BLOBCOPY_LISTS];
    blobcopy_file files[BLOBCOPY_OPEN];
    blobcopy_transfer transfers[BLOBCOPY_AT_ONCE];
    blobcopy_asked asked[BLOBCOPY_ASKED];
    uint32_t asked_count;
    uint32_t again;
    ports_kfs_dirent_t listing[BLOBCOPY_LISTING];
    unsigned char piece[LISTFRAME_PIECE_BYTES];
    unsigned char frame[LISTFRAME_MOST_BYTES];
    listframe work;
} blobcopy;

__attribute__((warn_unused_result)) bool blobcopy_init(blobcopy *copy, const blobcopy_config *config);

__attribute__((warn_unused_result)) bool blobcopy_source(blobcopy *copy, uint32_t list, uint32_t machine);

__attribute__((warn_unused_result)) blobcopy_rc blobcopy_look(blobcopy *copy, const blobcopy_event *event);

void blobcopy_passed(blobcopy *copy, uint32_t list, uint64_t place);

void blobcopy_look_over(blobcopy *copy, uint32_t list);

void blobcopy_cut(blobcopy *copy, uint32_t list, uint64_t place);

__attribute__((warn_unused_result)) uint64_t blobcopy_complete(const blobcopy *copy, uint32_t list);

__attribute__((warn_unused_result)) uint32_t blobcopy_missing(const blobcopy *copy, uint32_t list, blobcopy_file *files, uint32_t room);

void blobcopy_frame(blobcopy *copy, uint32_t machine, const listframe *frame);

__attribute__((warn_unused_result)) uint32_t blobcopy_turn(blobcopy *copy, uint64_t now_ms, uint32_t frames);

#endif
