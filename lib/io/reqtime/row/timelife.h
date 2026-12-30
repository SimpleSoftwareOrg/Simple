#ifndef LIB_IO_REQTIME_ROW_TIMELIFE_H
#define LIB_IO_REQTIME_ROW_TIMELIFE_H

#include "lib/io/reqtime/row/timerow.h"

enum { TIMELIFE_DIGITS = 12, TIMELIFE_RESERVED = 9 };

typedef enum { TIMELIFE_START = 1, TIMELIFE_STOP, TIMELIFE_SWITCH, TIMELIFE_VERSION, TIMELIFE_SIZE, TIMELIFE_KINDS } timelife_kind;

typedef struct timelife {
    uint32_t mark;
    uint8_t kind;
    uint8_t ended;
    uint8_t reserved_head[4];
    uint16_t layout;
    uint32_t lost;
    int64_t began_us;
    uint64_t log_bytes;
    uint32_t whole_us;
    char host[TIMELIFE_DIGITS];
    char application[TIMELIFE_DIGITS];
    char before[TIMELIFE_DIGITS];
    uint32_t reserved[TIMELIFE_RESERVED];
    uint32_t check;
} timelife;

_Static_assert(sizeof(timelife) == TIMEROW_BYTES, "a row of a life is as long as a row");
_Static_assert(offsetof(timelife, layout) == offsetof(timerow, layout), "both say their layout at one place");
_Static_assert(offsetof(timelife, lost) == offsetof(timerow, lost), "both say what was lost at one place");
_Static_assert(offsetof(timelife, began_us) == offsetof(timerow, began_us), "both have their day at one place");
_Static_assert(offsetof(timelife, log_bytes) == 24, "timelife.log_bytes is at 24");
_Static_assert(offsetof(timelife, whole_us) == 32, "timelife.whole_us is at 32");
_Static_assert(offsetof(timelife, host) == 36, "timelife.host is at 36");
_Static_assert(offsetof(timelife, check) == offsetof(timerow, check), "both have their check at one place");

void timelife_digits(char *digits, core_str_t digest);
__attribute__((warn_unused_result)) core_str_t timelife_text(const char *digits);
__attribute__((warn_unused_result)) timerow timelife_row(const timelife *life);
__attribute__((warn_unused_result)) bool timelife_read(const unsigned char *bytes, timelife *life);
__attribute__((warn_unused_result)) const char *timelife_kind_name(uint8_t kind);

#endif
