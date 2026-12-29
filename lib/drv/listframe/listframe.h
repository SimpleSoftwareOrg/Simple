#ifndef LIB_DRV_LISTFRAME_LISTFRAME_H
#define LIB_DRV_LISTFRAME_LISTFRAME_H

#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    LISTFRAME_HEAD_BYTES = 16,
    LISTFRAME_MOST_BYTES = 4096,
    LISTFRAME_PIECE_BYTES = 3968,
    LISTFRAME_TAIL_BYTES = 3584,
    LISTFRAME_VOTE_BYTES = 512,
    LISTFRAME_NAME_BYTES = 255,
    LISTFRAME_DIGEST_BYTES = 32,
    LISTFRAME_SYSTEMS = 16,
    LISTFRAME_MACHINES = 31,
    LISTFRAME_EVENT_BYTES = 65504,
    LISTFRAME_GROUP_LEAST = 56,
    LISTFRAME_GROUP_MOST = 67108904,
    LISTFRAME_GROUP_WORDS = 265
};

enum { LISTFRAME_WANTS_RESTART = 1, LISTFRAME_RELEASE_STEP = 2, LISTFRAME_NO_NEW_WORK = 4 };

typedef enum listframe_kind {
    LISTFRAME_NO_KIND = 0,
    LISTFRAME_SIGN = 3,
    LISTFRAME_PIECE = 5,
    LISTFRAME_STORED = 6,
    LISTFRAME_ASK = 9,
    LISTFRAME_PART = 10,
    LISTFRAME_TAIL = 12,
    LISTFRAME_TAIL_AT = 15,
    LISTFRAME_TAIL_DROP = 17,
    LISTFRAME_VOTE = 18
} listframe_kind;

typedef enum listframe_stored_answer {
    LISTFRAME_FITS = 1,
    LISTFRAME_BEHIND = 2,
    LISTFRAME_OLD_WRITER = 3,
    LISTFRAME_FULL = 4
} listframe_stored_answer;

typedef enum listframe_tail_answer {
    LISTFRAME_TAIL_FITS = 1,
    LISTFRAME_TAIL_BEHIND = 2,
    LISTFRAME_TAIL_FULL = 3,
    LISTFRAME_TAIL_DROPPED = 4,
    LISTFRAME_TAIL_DIFFERS = 5
} listframe_tail_answer;

typedef enum listframe_drop_step { LISTFRAME_DROP_IT = 1, LISTFRAME_GONE_HERE = 2 } listframe_drop_step;

typedef enum listframe_rc {
    LISTFRAME_OK = 0,
    LISTFRAME_BAD_LENGTH,
    LISTFRAME_BAD_ZERO,
    LISTFRAME_BAD_KIND,
    LISTFRAME_BAD_CRC,
    LISTFRAME_BAD_SIZE,
    LISTFRAME_BAD_NAME,
    LISTFRAME_BAD_NUMBER
} listframe_rc;

typedef struct listframe_crash {
    uint64_t number;
    uint64_t place;
    uint64_t digest;
    uint32_t times;
    uint32_t length;
    uint32_t cluster;
    uint32_t writer;
    uint16_t system;
    uint16_t kind;
} listframe_crash;

typedef struct listframe_sign {
    uint64_t boot;
    uint64_t end;
    uint64_t group;
    uint64_t past;
    uint64_t sums_place;
    uint64_t sums[LISTFRAME_SYSTEMS];
    listframe_crash crash;
    uint32_t cluster;
    uint32_t list;
    uint32_t machine;
    uint32_t disk;
    uint32_t writer;
    uint32_t group_crc;
    uint32_t sum_count;
    uint32_t jobs;
    uint32_t marks;
} listframe_sign;

typedef struct listframe_piece {
    uint64_t place;
    uint32_t list;
    uint32_t writer;
    uint32_t whole;
    uint32_t begin;
} listframe_piece;

typedef struct listframe_stored {
    uint64_t place;
    uint32_t list;
    uint32_t writer;
    uint32_t answer;
} listframe_stored;

typedef struct listframe_ask {
    uint64_t begin;
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
} listframe_ask;

typedef struct listframe_part {
    uint64_t whole;
    uint64_t begin;
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
} listframe_part;

typedef struct listframe_tail {
    uint64_t begin;
    uint64_t whole;
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
    uint32_t generation;
    uint16_t last;
} listframe_tail;

typedef struct listframe_tail_at {
    uint64_t begin;
    uint32_t generation;
    uint16_t answer;
} listframe_tail_at;

typedef struct listframe_tail_drop {
    uint32_t generation;
    uint16_t step;
} listframe_tail_drop;

typedef struct listframe_vote {
    uint32_t list;
} listframe_vote;

typedef struct listframe_body {
    listframe_sign sign;
    listframe_piece piece;
    listframe_stored stored;
    listframe_ask ask;
    listframe_part part;
    listframe_tail tail;
    listframe_tail_at tail_at;
    listframe_tail_drop tail_drop;
    listframe_vote vote;
} listframe_body;

typedef struct listframe {
    listframe_kind kind;
    uint32_t count;
    const unsigned char *bytes;
    core_str_t name;
    listframe_body body;
} listframe;

typedef enum listframe_together { LISTFRAME_WAITS = 0, LISTFRAME_WHOLE, LISTFRAME_OTHER, LISTFRAME_NO_ROOM } listframe_together;

typedef struct listframe_group {
    unsigned char *bytes;
    uint32_t cap;
    uint32_t whole;
    uint32_t missing;
    uint32_t list;
    uint32_t writer;
    uint64_t place;
    uint64_t marks[LISTFRAME_GROUP_WORDS];
} listframe_group;

__attribute__((warn_unused_result)) listframe_rc listframe_write(unsigned char frame[LISTFRAME_MOST_BYTES], uint32_t *length, const listframe *from);
__attribute__((warn_unused_result)) listframe_rc listframe_read(const unsigned char *frame, uint32_t length, listframe *into);

void listframe_group_begin(listframe_group *group, unsigned char *bytes, uint32_t cap);
__attribute__((warn_unused_result)) listframe_together listframe_group_take(listframe_group *group, const listframe *piece);

#endif
