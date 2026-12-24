#ifndef LIB_DS_FAULTBOOK_FAULTBOOK_H
#define LIB_DS_FAULTBOOK_FAULTBOOK_H

#include <stdbool.h>
#include <stdint.h>

enum { FAULTBOOK_OPEN_MOST = 1024, FAULTBOOK_ROWS = 2048, FAULTBOOK_KINDS = 4096, FAULTBOOK_TREE_BYTES = 32, FAULTBOOK_PAIR = 2 };

typedef enum {
    FAULTBOOK_SEEN_NOWHERE = 0,
    FAULTBOOK_SEEN_IN_PRODUCTION,
    FAULTBOOK_SEEN_BY_END_TO_END_TEST,
    FAULTBOOK_SEEN_BY_EXPLORER,
    FAULTBOOK_SEEN_BY_READER,
    FAULTBOOK_SEEN_BY_ALARM,
    FAULTBOOK_SEEN_ON_RED_MAIN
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

typedef enum { FAULTBOOK_STANDS_OPEN = 0, FAULTBOOK_BY_CONTROL, FAULTBOOK_BY_EXCEPTION } faultbook_how;

typedef enum { FAULTBOOK_NEVER_SWEPT = 0, FAULTBOOK_SWEEP_WANTED, FAULTBOOK_SWEPT } faultbook_sweep_state;

typedef struct faultbook_fault {
    uint64_t fault;
    uint64_t earlier;
    uint64_t kind;
    uint64_t writer;
    uint64_t check;
    uint64_t yes;
    uint64_t closing;
    uint8_t tree[FAULTBOOK_TREE_BYTES];
    uint32_t until_day;
    uint32_t closed_day;
    faultbook_seen seen;
    faultbook_answer answer;
    faultbook_control control;
    faultbook_how how;
} faultbook_fault;

typedef struct faultbook_sweep {
    uint64_t faults[FAULTBOOK_PAIR];
    uint64_t writers[FAULTBOOK_PAIR];
} faultbook_sweep;

typedef struct faultbook_kind {
    uint64_t kind;
    uint64_t last_fault;
    uint64_t last_writer;
    faultbook_sweep sweep;
    uint32_t faults;
    faultbook_sweep_state state;
} faultbook_kind;

typedef struct faultbook {
    uint64_t closings;
    uint32_t count;
    uint32_t held;
    uint64_t kind_count;
    faultbook_fault faults[FAULTBOOK_ROWS];
    faultbook_kind kinds[FAULTBOOK_KINDS];
} faultbook;

_Static_assert(sizeof(faultbook_fault) == 112, "a fault is 112 bytes without a gap");
_Static_assert(sizeof(faultbook_kind) == 64, "a kind is 64 bytes without a gap");
_Static_assert(sizeof(faultbook) == 491544, "a book is 491,544 bytes without a gap");

typedef enum {
    FAULTBOOK_NO_FACT = 0,
    FAULTBOOK_OPENED,
    FAULTBOOK_KIND_NAMED,
    FAULTBOOK_ANSWER_CHOSEN,
    FAULTBOOK_PROVEN,
    FAULTBOOK_EXCUSED,
    FAULTBOOK_ASKED_TO_CLOSE,
    FAULTBOOK_OPENED_AGAIN,
    FAULTBOOK_SWEEP_FINISHED
} faultbook_what;

typedef struct faultbook_fact {
    uint64_t fault;
    uint64_t earlier;
    uint64_t kind;
    uint64_t writer;
    uint64_t check;
    uint64_t yes;
    uint8_t tree[FAULTBOOK_TREE_BYTES];
    uint32_t day;
    uint32_t until_day;
    faultbook_what what;
    faultbook_seen seen;
    faultbook_answer answer;
} faultbook_fact;

typedef enum {
    FAULTBOOK_YES = 0,
    FAULTBOOK_ASKS_FOR_A_SWEEP,
    FAULTBOOK_UNKNOWN_FACT,
    FAULTBOOK_INCOMPLETE,
    FAULTBOOK_FAULT_KNOWN,
    FAULTBOOK_EARLIER_IS_OPEN,
    FAULTBOOK_FULL,
    FAULTBOOK_NO_SUCH_FAULT,
    FAULTBOOK_ALREADY_CLOSED,
    FAULTBOOK_KIND_KNOWN,
    FAULTBOOK_KINDS_FULL,
    FAULTBOOK_NO_KIND,
    FAULTBOOK_NOTHING_CHOSEN,
    FAULTBOOK_OTHER_CHECK,
    FAULTBOOK_NO_YES,
    FAULTBOOK_NO_END,
    FAULTBOOK_ENDED,
    FAULTBOOK_NOT_PROVEN,
    FAULTBOOK_NOT_ENOUGH,
    FAULTBOOK_STILL_OPEN,
    FAULTBOOK_NO_SWEEP_WANTED
} faultbook_rc;

faultbook_rc faultbook_apply(faultbook *book, const faultbook_fact *fact);
faultbook_rc faultbook_may_close(const faultbook *book, uint64_t fault, uint32_t day);
const faultbook_fault *faultbook_find(const faultbook *book, uint64_t fault);
const faultbook_kind *faultbook_find_kind(const faultbook *book, uint64_t kind);
const faultbook_fault *faultbook_ended(const faultbook *book, uint32_t day);
bool faultbook_is_open(const faultbook_fault *fault, uint32_t day);

#endif
