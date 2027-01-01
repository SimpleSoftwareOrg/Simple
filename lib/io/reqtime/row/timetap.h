#ifndef LIB_IO_REQTIME_ROW_TIMETAP_H
#define LIB_IO_REQTIME_ROW_TIMETAP_H

#include "lib/io/reqtime/row/timerow.h"

enum { TIMETAP_REQUESTS = 2, TIMETAP_RESERVED = 4 };

typedef enum { TIMETAP_PRESS = 1, TIMETAP_GO, TIMETAP_BACK, TIMETAP_NEXT, TIMETAP_KINDS } timetap_kind;

typedef enum { TIMETAP_DRAWN = 1, TIMETAP_FAILED, TIMETAP_LEFT, TIMETAP_HIDDEN, TIMETAP_ENDS } timetap_end;

typedef enum { TIMETAP_REST, TIMETAP_HEARD_DOWN, TIMETAP_HEARD_UP, TIMETAP_TAKEN, TIMETAP_GIVEN, TIMETAP_ACTED, TIMETAP_LINKS } timetap_link;

typedef struct timetap {
    uint32_t mark;
    uint8_t kind;
    uint8_t ended;
    uint8_t reserved_head[4];
    uint16_t layout;
    uint32_t lost;
    int64_t told_us;
    int64_t numbers[TIMETAP_REQUESTS];
    uint32_t reacted_ms;
    uint32_t sent_ms[TIMETAP_REQUESTS];
    uint32_t answered_ms[TIMETAP_REQUESTS];
    uint32_t drawn_ms;
    uint32_t missed;
    uint32_t links_ms[TIMETAP_LINKS];
    uint32_t reserved[TIMETAP_RESERVED];
    uint32_t check;
} timetap;

_Static_assert(sizeof(timetap) == TIMEROW_BYTES, "a tap is as long as a row");
_Static_assert(offsetof(timetap, layout) == offsetof(timerow, layout), "both say their layout at one place");
_Static_assert(offsetof(timetap, lost) == offsetof(timerow, lost), "both say what was lost at one place");
_Static_assert(offsetof(timetap, told_us) == offsetof(timerow, began_us), "both have their day at one place");
_Static_assert(offsetof(timetap, numbers) == 24, "timetap.numbers is at 24");
_Static_assert(offsetof(timetap, missed) == 64, "timetap.missed is at 64");
_Static_assert(offsetof(timetap, links_ms) == 68, "timetap.links_ms is at 68");
_Static_assert(offsetof(timetap, check) == offsetof(timerow, check), "both have their check at one place");

__attribute__((warn_unused_result)) timerow timetap_row(const timetap *tap);
__attribute__((warn_unused_result)) bool timetap_read(const unsigned char *bytes, timetap *tap);
__attribute__((warn_unused_result)) const char *timetap_kind_name(uint8_t kind);
__attribute__((warn_unused_result)) const char *timetap_end_name(uint8_t ended);

#endif
