#ifndef LIB_DS_FAULTBOOK_FAULTBOOK_H
#define LIB_DS_FAULTBOOK_FAULTBOOK_H

#include <stdbool.h>
#include <stdint.h>

enum {
    FAULTBOOK_OPEN_MOST = 1024,
    FAULTBOOK_ROWS = 2048,
    FAULTBOOK_KINDS = 4096,
    FAULTBOOK_SWEEPS = 4096,
    FAULTBOOK_TREE_BYTES = 32,
    FAULTBOOK_PAIR = 2
};

static const uint64_t FAULTBOOK_DAY_US = 86400000000;

typedef enum {
    FAULTBOOK_SEEN_NOT_SAID = 0,
    FAULTBOOK_SEEN_IN_PRODUCTION,
    FAULTBOOK_SEEN_BY_END_TO_END_TEST,
    FAULTBOOK_SEEN_BY_EXPLORER,
    FAULTBOOK_SEEN_BY_READER,
    FAULTBOOK_SEEN_BY_ALARM,
    FAULTBOOK_SEEN_ON_RED_MAIN,
    FAULTBOOK_SEEN_BY_TEST_RUN
} faultbook_seen;

typedef enum {
    FAULTBOOK_NO_ANSWER = 0,
    FAULTBOOK_BY_DESIGN,
    FAULTBOOK_LINE_IN_A_TEST,
    FAULTBOOK_SMALLER_TEST,
    FAULTBOOK_NEW_CHECK,
    FAULTBOOK_LIMIT,
    FAULTBOOK_ALARM,
    FAULTBOOK_REHEARSAL
} faultbook_answer;

typedef enum { FAULTBOOK_CONTROL_NOT_PROVEN = 0, FAULTBOOK_CONTROL_PROVEN, FAULTBOOK_CONTROL_NOT_ENOUGH } faultbook_control;

typedef enum {
    FAULTBOOK_STANDS_OPEN = 0,
    FAULTBOOK_BY_CONTROL,
    FAULTBOOK_BY_EXCEPTION,
    FAULTBOOK_AS_DOUBLE,
    FAULTBOOK_AS_NONE,
    FAULTBOOK_CONTROL_TAKEN_OUT
} faultbook_how;

typedef enum { FAULTBOOK_NOT_ON_ITS_WAY = 0, FAULTBOOK_ON_ITS_WAY, FAULTBOOK_LANDED } faultbook_landing;

typedef enum { FAULTBOOK_ITEM_AT_WORK = 0, FAULTBOOK_ITEM_WAITING, FAULTBOOK_ITEM_ENDED } faultbook_turn;

typedef enum { FAULTBOOK_WORK_NEVER_LANDS = 0, FAULTBOOK_WORK_ALWAYS_LANDS, FAULTBOOK_WORK_MAY_LAND } faultbook_work;

typedef enum {
    FAULTBOOK_NO_SWEEP = 0,
    FAULTBOOK_SWEEP_WANTED,
    FAULTBOOK_SWEEP_OUT,
    FAULTBOOK_SWEEP_OVER,
    FAULTBOOK_SWEEP_LOST
} faultbook_sweep_state;

typedef struct faultbook_item {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} faultbook_item;

typedef struct faultbook_fault {
    uint64_t fault;
    uint64_t earlier;
    uint64_t other;
    uint64_t kind;
    uint64_t writer;
    uint64_t answered;
    uint64_t check;
    uint64_t yes;
    uint64_t closing;
    uint64_t until_us;
    uint64_t closed_us;
    faultbook_item item;
    faultbook_item made_in;
    faultbook_item guard_in;
    uint8_t tree[FAULTBOOK_TREE_BYTES];
    uint32_t project;
    uint32_t joined;
    faultbook_seen seen;
    faultbook_answer answer;
    faultbook_control control;
    faultbook_how how;
    faultbook_landing landing;
    faultbook_turn turn;
} faultbook_fault;

typedef struct faultbook_member {
    uint64_t fault;
    uint64_t writer;
    faultbook_item item;
    uint32_t project;
    uint32_t joined;
} faultbook_member;

typedef struct faultbook_kind {
    uint64_t kind;
    uint64_t faults;
    faultbook_member gone;
} faultbook_kind;

typedef struct faultbook_sweep {
    uint64_t kind;
    uint64_t second;
    uint64_t asked_us;
    uint64_t round;
    uint32_t project;
    faultbook_sweep_state state;
} faultbook_sweep;

typedef struct faultbook {
    uint64_t closings;
    uint64_t kind_count;
    uint32_t count;
    uint32_t held;
    uint32_t sweep_count;
    uint32_t joinings;
    faultbook_fault faults[FAULTBOOK_ROWS];
    faultbook_kind kinds[FAULTBOOK_KINDS];
    faultbook_sweep sweeps[FAULTBOOK_SWEEPS];
} faultbook;

_Static_assert(sizeof(faultbook_fault) == 200, "a fault is 200 bytes without a gap");
_Static_assert(sizeof(faultbook_kind) == 56, "a kind is 56 bytes without a gap");
_Static_assert(sizeof(faultbook_sweep) == 40, "a sweep is 40 bytes without a gap");
_Static_assert(sizeof(faultbook) == 802848, "a book is 802,848 bytes without a gap");

typedef enum {
    FAULTBOOK_NO_FACT = 0,
    FAULTBOOK_OPENED,
    FAULTBOOK_KIND_NAMED,
    FAULTBOOK_ANSWER_CHOSEN,
    FAULTBOOK_PROVEN,
    FAULTBOOK_EXCUSED,
    FAULTBOOK_ASKED_TO_CLOSE,
    FAULTBOOK_OPENED_AGAIN,
    FAULTBOOK_ITEM_WAITS,
    FAULTBOOK_ITEM_GOES_TO_LANDING,
    FAULTBOOK_WORK_ENDED,
    FAULTBOOK_WORK_WENT_BACK,
    FAULTBOOK_IS_A_DOUBLE,
    FAULTBOOK_WAS_NONE,
    FAULTBOOK_SWEEP_ASKED,
    FAULTBOOK_SWEEP_FINISHED,
    FAULTBOOK_SWEEP_NOT_TAKEN
} faultbook_what;

typedef struct faultbook_fact {
    uint64_t fault;
    uint64_t earlier;
    uint64_t other;
    uint64_t kind;
    uint64_t writer;
    uint64_t answered;
    uint64_t check;
    uint64_t yes;
    uint64_t now_us;
    uint64_t until_us;
    faultbook_item item;
    uint8_t tree[FAULTBOOK_TREE_BYTES];
    uint32_t project;
    faultbook_what what;
    faultbook_seen seen;
    faultbook_answer answer;
    faultbook_work work;
    bool done;
} faultbook_fact;

typedef struct faultbook_ask {
    uint64_t kind;
    uint64_t round;
    faultbook_member pair[FAULTBOOK_PAIR];
    uint32_t project;
} faultbook_ask;

typedef enum {
    FAULTBOOK_YES = 0,
    FAULTBOOK_ASKS_FOR_A_SWEEP,
    FAULTBOOK_UNKNOWN_FACT,
    FAULTBOOK_INCOMPLETE,
    FAULTBOOK_FAULT_KNOWN,
    FAULTBOOK_FULL,
    FAULTBOOK_NO_SUCH_FAULT,
    FAULTBOOK_ALREADY_CLOSED,
    FAULTBOOK_KINDS_FULL,
    FAULTBOOK_SWEEPS_FULL,
    FAULTBOOK_NO_KIND,
    FAULTBOOK_NOTHING_CHOSEN,
    FAULTBOOK_OTHER_ANSWER,
    FAULTBOOK_OTHER_CHECK,
    FAULTBOOK_NO_YES,
    FAULTBOOK_NO_END,
    FAULTBOOK_ENDED,
    FAULTBOOK_NOT_PROVEN,
    FAULTBOOK_NOT_ENOUGH,
    FAULTBOOK_NOT_LANDED,
    FAULTBOOK_NOBODY_WAITS,
    FAULTBOOK_STILL_OPEN,
    FAULTBOOK_UNKNOWN_WORK,
    FAULTBOOK_NO_OTHER_FAULT,
    FAULTBOOK_NO_SWEEP_WANTED,
    FAULTBOOK_NO_SWEEP_OUT
} faultbook_rc;

__attribute__((warn_unused_result)) faultbook_rc faultbook_apply(faultbook *book, const faultbook_fact *fact);
__attribute__((warn_unused_result)) faultbook_rc faultbook_may_close(const faultbook *book, uint64_t fault, uint64_t now_us);
__attribute__((warn_unused_result)) bool faultbook_is_open(const faultbook_fault *fault, uint64_t now_us);
__attribute__((warn_unused_result)) const faultbook_fault *faultbook_find(const faultbook *book, uint64_t fault);
__attribute__((warn_unused_result)) const faultbook_fault *faultbook_find_item(const faultbook *book, faultbook_item item);
__attribute__((warn_unused_result)) const faultbook_kind *faultbook_find_kind(const faultbook *book, uint64_t kind);
__attribute__((warn_unused_result)) const faultbook_sweep *faultbook_find_sweep(const faultbook *book, uint64_t kind, uint32_t project);
__attribute__((warn_unused_result)) const faultbook_fault *faultbook_next_to_open(const faultbook *book, uint64_t now_us);
__attribute__((warn_unused_result)) const faultbook_fault *faultbook_next_to_close(const faultbook *book, uint64_t now_us);
__attribute__((warn_unused_result)) bool faultbook_next_to_sweep(const faultbook *book, uint64_t now_us, faultbook_ask *ask);

#endif
