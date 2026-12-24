#ifndef LIB_DS_LANDLINE_LANDLINE_H
#define LIB_DS_LANDLINE_LANDLINE_H

#include <stdbool.h>
#include <stdint.h>

enum { LANDLINE_CHANGES = 64, LANDLINE_MARKS = 16 };

typedef enum {
    LANDLINE_NO_FACT = 0,
    LANDLINE_JOINED,
    LANDLINE_LEFT,
    LANDLINE_LANDING,
    LANDLINE_LANDED,
    LANDLINE_MAIN_MOVED,
    LANDLINE_MAIN_RED,
    LANDLINE_MAIN_GREEN
} landline_kind;

typedef enum { LANDLINE_WITHDRAWN = 0, LANDLINE_SENT_BACK } landline_why;

typedef struct landline_mark {
    uint32_t check;
    uint32_t time_s;
} landline_mark;

typedef struct landline_fact {
    uint64_t digest;
    landline_kind kind;
    uint32_t seat;
    uint32_t change;
    uint32_t other_seat;
    landline_why why;
    uint32_t check;
    uint32_t main_number;
    uint32_t time_s;
    bool repair;
} landline_fact;

typedef struct landline_change {
    uint32_t seat;
    uint32_t change;
    uint32_t repair;
    uint32_t place;
} landline_change;

typedef struct landline {
    uint64_t main_digest;
    uint32_t main_number;
    uint32_t landing;
    uint32_t newest_seat;
    uint32_t newest_place;
    uint32_t count;
    uint32_t mark_count;
    landline_change changes[LANDLINE_CHANGES];
    landline_mark marks[LANDLINE_MARKS];
} landline;

typedef enum {
    LANDLINE_APPLIED = 0,
    LANDLINE_UNKNOWN_FACT,
    LANDLINE_LANDING_OPEN,
    LANDLINE_SEAT_USED,
    LANDLINE_CHANGE_WAITS,
    LANDLINE_FULL,
    LANDLINE_NO_SUCH_SEAT,
    LANDLINE_NO_SUCH_STACK,
    LANDLINE_NO_LANDING,
    LANDLINE_OTHER_DIGEST,
    LANDLINE_OLD_MAIN,
    LANDLINE_ALREADY_MARKED,
    LANDLINE_MARKS_FULL,
    LANDLINE_NOT_MARKED
} landline_rc;

landline_rc landline_apply(landline *line, const landline_fact *fact);
uint64_t landline_digest(const landline *line, uint32_t depth);

#endif
