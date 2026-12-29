#ifndef LIB_DRV_BLOBCOPY_TESTS_BLOBCOPY_KIT_H
#define LIB_DRV_BLOBCOPY_TESTS_BLOBCOPY_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/blobcopy/blobcopy.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/sim/simfs/simfs.h"

enum {
    BLOBCOPY_KIT_LEAD = 0,
    BLOBCOPY_KIT_COPY = 1,
    BLOBCOPY_KIT_SIDES = 2,
    BLOBCOPY_KIT_DOCS = 0,
    BLOBCOPY_KIT_PROGS = 1,
    BLOBCOPY_KIT_PARTS = 2,
    BLOBCOPY_KIT_DISKS = 3
};

enum {
    BLOBCOPY_KIT_FILES = 40,
    BLOBCOPY_KIT_DOCS_BYTES = 7000000,
    BLOBCOPY_KIT_PROGS_BYTES = 1000000,
    BLOBCOPY_KIT_PARTS_BYTES = 4000000,
    BLOBCOPY_KIT_OVERHEAD = 131072,
    BLOBCOPY_KIT_ROOM_BYTES = 5000000,
    BLOBCOPY_KIT_MAX_FILE = 3000000
};

enum {
    BLOBCOPY_KIT_LIST_ONE = 1,
    BLOBCOPY_KIT_LIST_TWO = 2,
    BLOBCOPY_KIT_IO_SYS = 3,
    BLOBCOPY_KIT_BLOB_KIND = 20,
    BLOBCOPY_KIT_ALT_SYS = 4,
    BLOBCOPY_KIT_ALT_KIND = 7,
    BLOBCOPY_KIT_ALT_BYTES = 40,
    BLOBCOPY_KIT_EVENT_MAX = 56,
    BLOBCOPY_KIT_EVENTS = 1040,
    BLOBCOPY_KIT_TOLD = 128,
    BLOBCOPY_KIT_ASKS = 32,
    BLOBCOPY_KIT_FRAMES = 64
};

enum {
    BLOBCOPY_KIT_PLACE_FIRST = 64,
    BLOBCOPY_KIT_PLACE_STEP = 128
};

typedef struct blobcopy_kit_told {
    uint32_t side;
    blobcopy_says what;
    uint64_t place;
} blobcopy_kit_told;

typedef struct blobcopy_kit_ask_log {
    uint32_t side;
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
    uint64_t begin;
} blobcopy_kit_ask_log;

typedef struct blobcopy_kit_record {
    unsigned char bytes[BLOBCOPY_KIT_EVENT_MAX];
    uint32_t length;
    uint32_t list;
    uint32_t cluster;
    uint32_t writer;
    uint16_t system;
    uint16_t kind;
    uint64_t place;
    uint64_t number;
} blobcopy_kit_record;

typedef struct blobcopy_kit_side {
    blobcopy copy;
    simfs_t disks[BLOBCOPY_KIT_DISKS];
    _Alignas(16) unsigned char docs_mem[BLOBCOPY_KIT_DOCS_BYTES + BLOBCOPY_KIT_OVERHEAD];
    _Alignas(16) unsigned char progs_mem[BLOBCOPY_KIT_PROGS_BYTES + BLOBCOPY_KIT_OVERHEAD];
    _Alignas(16) unsigned char parts_mem[BLOBCOPY_KIT_PARTS_BYTES + BLOBCOPY_KIT_OVERHEAD];
    unsigned char room[BLOBCOPY_KIT_ROOM_BYTES];
    uint32_t room_bytes;
    uint32_t side;
    bool made_again_blob;
} blobcopy_kit_side;

typedef struct blobcopy_kit {
    blobcopy_kit_side sides[BLOBCOPY_KIT_SIDES];
    blobcopy_kit_record events[BLOBCOPY_KIT_EVENTS];
    uint32_t event_count;
    blobcopy_kit_told told[BLOBCOPY_KIT_TOLD];
    uint32_t told_count;
    blobcopy_kit_ask_log asks[BLOBCOPY_KIT_ASKS];
    uint32_t ask_count;
    uint64_t now_ms;
    uint64_t parts_sent;
    uint64_t part_bytes_sent;
    uint64_t frames_sent;
    uint64_t bad_frames;
    bool cut;
    uint64_t lose_part;
    uint64_t change_part;
    bool change_always;
    bool double_all;
    uint64_t part_seen;
    bool lose_next_part;
    bool double_next_part;
    bool change_next_part;
} blobcopy_kit;

extern blobcopy_kit blobcopy_kit_world;

void blobcopy_kit_reset(void);

__attribute__((warn_unused_result)) bool blobcopy_kit_restart(uint32_t side, uint32_t room_bytes);

typedef struct blobcopy_kit_spec {
    size_t size;
    uint32_t seed;
} blobcopy_kit_spec;

void blobcopy_kit_fill(unsigned char *out, size_t size, uint32_t seed);

__attribute__((warn_unused_result)) bool blobcopy_kit_file(uint32_t side, uint32_t folder, blobcopy_kit_spec spec,
                                                           unsigned char digest[LISTFRAME_DIGEST_BYTES]);

__attribute__((warn_unused_result)) bool blobcopy_kit_has(uint32_t side, uint32_t folder, const unsigned char digest[LISTFRAME_DIGEST_BYTES]);

__attribute__((warn_unused_result)) bool blobcopy_kit_equal(uint32_t side, uint32_t folder, blobcopy_kit_spec spec,
                                                            const unsigned char digest[LISTFRAME_DIGEST_BYTES]);

__attribute__((warn_unused_result)) bool blobcopy_kit_remove(uint32_t side, uint32_t folder, const unsigned char digest[LISTFRAME_DIGEST_BYTES]);

__attribute__((warn_unused_result)) bool blobcopy_kit_empty_disk(uint32_t side, uint32_t disk);

void blobcopy_kit_hex(char out[65], const unsigned char digest[LISTFRAME_DIGEST_BYTES]);

__attribute__((warn_unused_result)) blobcopy_kit_record *blobcopy_kit_add_plain(uint32_t list);

__attribute__((warn_unused_result)) blobcopy_kit_record *blobcopy_kit_add_blob(uint32_t list, const unsigned char digest[LISTFRAME_DIGEST_BYTES],
                                                                               uint64_t bytes, uint8_t outcome);

__attribute__((warn_unused_result)) blobcopy_kit_record *blobcopy_kit_add_alt(uint32_t list, const unsigned char digest[LISTFRAME_DIGEST_BYTES]);

__attribute__((warn_unused_result)) blobcopy_rc blobcopy_kit_feed(uint32_t side, const blobcopy_kit_record *rec);

void blobcopy_kit_walk_no_over(uint32_t side);

void blobcopy_kit_walk(uint32_t side);

void blobcopy_kit_round(void);

void blobcopy_kit_rounds(uint32_t count);

__attribute__((warn_unused_result)) uint32_t blobcopy_kit_told_count(uint32_t side, blobcopy_says what);

void blobcopy_kit_clear_stats(void);

void blobcopy_kit_put_u64(unsigned char *into, uint64_t value);

void blobcopy_kit_rows(blobcopy_row rows[3]);

#endif
