#ifndef LIB_DS_LANDLINE_LANDLINE_H
#define LIB_DS_LANDLINE_LANDLINE_H

#include <stdbool.h>
#include <stdint.h>

enum { LANDLINE_CHANGES = 64, LANDLINE_MARKS = 16, LANDLINE_NAMED_REDS = 16 };
enum { LANDLINE_REPAIR_STACK = 16, LANDLINE_BUILDS = LANDLINE_REPAIR_STACK + 1 };

typedef enum {
    LANDLINE_NO_FACT = 0,
    LANDLINE_JOINED,
    LANDLINE_LEFT,
    LANDLINE_LANDING,
    LANDLINE_LANDED,
    LANDLINE_MAIN_MOVED,
    LANDLINE_MAIN_RED,
    LANDLINE_MAIN_GREEN,
    LANDLINE_BUILD_STARTED,
    LANDLINE_BUILD_ENDED,
    LANDLINE_RED_CLEARED,
    LANDLINE_HELD,
    LANDLINE_LANDING_REFUSED,
    LANDLINE_PUT_FIRST
} landline_kind;

typedef enum { LANDLINE_USUAL = 0, LANDLINE_REPAIR_OF_LATEST, LANDLINE_REPAIR_FOR_PRODUCTION } landline_repair;

typedef enum { LANDLINE_WITHDRAWN = 0, LANDLINE_SENT_BACK } landline_why;

typedef enum { LANDLINE_RUNNING = 0, LANDLINE_DONE, LANDLINE_MACHINE_FAILED, LANDLINE_VOID } landline_how;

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
    uint32_t build;
    uint32_t depth;
    uint32_t machine;
    landline_how how;
    uint32_t required;
    uint32_t seen;
    uint32_t reds;
    uint32_t named_reds[LANDLINE_NAMED_REDS];
    uint16_t repair;
    bool alone;
} landline_fact;

typedef struct landline_change {
    uint32_t seat;
    uint32_t change;
    uint16_t repair;
    uint16_t alone;
    uint32_t place;
    uint32_t blocker;
} landline_change;

typedef struct landline_build {
    uint64_t digest;
    uint32_t number;
    uint32_t machine;
    uint32_t started_s;
    landline_how how;
    uint32_t required;
    uint32_t seen;
    uint32_t reds;
    uint32_t cleared;
    uint32_t named_reds[LANDLINE_NAMED_REDS];
} landline_build;

typedef struct landline {
    uint64_t main_digest;
    uint32_t main_number;
    uint32_t landing;
    uint32_t newest_seat;
    uint32_t newest_place;
    uint32_t newest_build;
    uint32_t count;
    uint32_t held;
    uint32_t mark_count;
    landline_build builds[LANDLINE_BUILDS];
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
    LANDLINE_NOT_MARKED,
    LANDLINE_BUILD_KNOWN,
    LANDLINE_BUILDS_FULL,
    LANDLINE_NO_SUCH_BUILD,
    LANDLINE_BUILD_OVER,
    LANDLINE_NO_SUCH_RED,
    LANDLINE_HELD_ALREADY,
    LANDLINE_NOT_AHEAD,
    LANDLINE_IS_TRIED,
    LANDLINE_FIRST_ALREADY
} landline_rc;

__attribute__((warn_unused_result)) landline_rc landline_apply(landline *line, const landline_fact *fact);
__attribute__((warn_unused_result)) uint32_t landline_waiting(const landline *line);
__attribute__((warn_unused_result)) uint64_t landline_digest(const landline *line, uint32_t depth);
__attribute__((warn_unused_result)) bool landline_depth_of(const landline *line, uint64_t digest, uint32_t *depth);

#endif
