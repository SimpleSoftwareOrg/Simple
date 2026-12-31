#ifndef LIB_IO_REQTIME_ROW_TIMEROW_H
#define LIB_IO_REQTIME_ROW_TIMEROW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    TIMEROW_BYTES = 112,
    TIMEROW_NAME_BYTES = 36,
    TIMEROW_MARK = 0x31545253,
    TIMEROW_LAYOUT = 1,
    TIMEROW_LAYOUT_TAP = 2,
    TIMEROW_LAYOUT_LIFE = 3
};

typedef enum {
    TIMEROW_CALL = 1,
    TIMEROW_PAGE,
    TIMEROW_PRESS,
    TIMEROW_PICTURE,
    TIMEROW_MEASUREMENT,
    TIMEROW_FILE,
    TIMEROW_MEDIA,
    TIMEROW_HOOK,
    TIMEROW_KEYS,
    TIMEROW_TURN,
    TIMEROW_AHEAD,
    TIMEROW_KINDS
} timerow_kind;

typedef enum { TIMEROW_WHOLE = 1, TIMEROW_CUT, TIMEROW_UNANSWERED, TIMEROW_UNKNOWN, TIMEROW_ENDS } timerow_end;

typedef struct timerow {
    uint32_t mark;
    uint8_t kind;
    uint8_t ended;
    uint16_t status;
    uint8_t failed;
    uint8_t name_bytes;
    uint16_t layout;
    uint32_t lost;
    int64_t began_us;
    uint32_t whole_us;
    uint32_t wait_us;
    uint32_t own_us;
    uint32_t sync_us;
    uint32_t outside_us;
    uint32_t still_us;
    uint32_t send_us;
    uint32_t reader_us;
    uint32_t longest_us;
    uint32_t bytes_in;
    uint32_t bytes_out;
    uint16_t syncs;
    uint16_t calls;
    char name[TIMEROW_NAME_BYTES];
    uint32_t check;
} timerow;

_Static_assert(sizeof(timerow) == TIMEROW_BYTES, "a row is 112 bytes");
_Static_assert(offsetof(timerow, began_us) == 16, "timerow.began_us is at 16");
_Static_assert(offsetof(timerow, name) == 72, "timerow.name is at 72");
_Static_assert(offsetof(timerow, check) == 108, "timerow.check is at 108");

void timerow_name(timerow *row, core_str_t name);
void timerow_seal(timerow *row);
void timerow_seal_as(timerow *row, uint16_t layout);
__attribute__((warn_unused_result)) bool timerow_whole(const unsigned char *bytes, uint16_t layout, timerow *row);
__attribute__((warn_unused_result)) bool timerow_read(const unsigned char *bytes, timerow *row);
__attribute__((warn_unused_result)) const char *timerow_kind_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *timerow_end_name(uint8_t ended);

#endif
