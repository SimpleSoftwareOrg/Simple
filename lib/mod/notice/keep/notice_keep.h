#ifndef LIB_MOD_NOTICE_KEEP_NOTICE_KEEP_H
#define LIB_MOD_NOTICE_KEEP_NOTICE_KEEP_H

#include <stddef.h>
#include <stdint.h>

#include "lib/ds/noticerule/noticerule.h"
#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    NOTICE_KEEP_COMES_BACK_S = 600,
    NOTICE_KEEP_CLOSED_S = 172800,
    NOTICE_KEEP_NEWS_S = 604800,
    NOTICE_KEEP_LATER_S = 604800
};

enum {
    NOTICE_KEEP_SPARED = 16,
    NOTICE_KEEP_PLAIN_MOST = NOTICE_BOOK_ROWS - NOTICE_KEEP_SPARED,
    NOTICE_KEEP_URGENT_MOST = NOTICE_BOOK_ROWS - 1,
    NOTICE_KEEP_ROOM_AGAIN = NOTICE_KEEP_PLAIN_MOST - 16,
    NOTICE_KEEP_IN_ONE_STEP = 128,
    NOTICE_KEEP_KEPT_BYTES = 96
};

typedef struct notice_keep_row {
    uint16_t kind;
    noticerule_row rule;
} notice_keep_row;

typedef struct notice_keep_table {
    const notice_keep_row *rows;
    uint32_t count;
    uint16_t full_kind;
    uint16_t reserved;
} notice_keep_table;

typedef struct notice_keep_cause {
    uint8_t subject[NOTICE_SUBJECT_BYTES];
    uint64_t number;
    uint64_t seq;
    uint64_t raised[NOTICE_SYSTEM_MOST];
    uint64_t ended[NOTICE_SYSTEM_MOST];
    uint16_t kind;
    uint8_t open;
    uint8_t last;
    uint16_t not_taken;
    uint16_t reserved;
} notice_keep_cause;

typedef struct notice_keep_request {
    uint64_t seq;
    notice_raise raise;
    notice_over over;
    uint8_t what;
    uint8_t heard;
    uint8_t reserved[6];
    unsigned char tail[NOTICE_TAIL_MOST];
} notice_keep_request;

typedef struct notice_keep_heard {
    notice_keep_cause causes[NOTICE_BOOK_ROWS];
    uint64_t last;
    uint64_t least;
    int64_t time_us;
    uint32_t count;
    uint32_t reserved;
    notice_keep_request requests[NOTICE_KEEP_IN_ONE_STEP];
} notice_keep_heard;

typedef struct keep_state {
    notice_book book;
    notice_keep_table table;
    notice_keep_heard heard;
} keep_state;

_Static_assert(sizeof(notice_kept) == NOTICE_KEEP_KEPT_BYTES, "the fixed part of notice.kept");
_Static_assert(sizeof(notice_keep_cause) == 296, "a cause that was heard is 296 bytes");
_Static_assert(sizeof(notice_keep_request) == 1232, "a request of the step is 1,232 bytes");
_Static_assert(sizeof(notice_keep_heard) == 460832, "what was heard is 460,832 bytes");
_Static_assert(offsetof(keep_state, table) == sizeof(notice_book), "the table follows the book");
_Static_assert(sizeof(keep_state) == 1796152, "the state is 1,796,152 bytes");

extern const ev_module keep_module;

#endif
