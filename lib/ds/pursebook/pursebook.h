#ifndef LIB_DS_PURSEBOOK_PURSEBOOK_H
#define LIB_DS_PURSEBOOK_PURSEBOOK_H

#include <stdbool.h>
#include <stdint.h>

#define PURSEBOOK_WHOLE_RUN INT64_MAX

enum {
    PURSEBOOK_PURSES = 32,
    PURSEBOOK_LIVE_MOST = 64,
    PURSEBOOK_RUN_ROWS = 128,
    PURSEBOOK_ANSWERS_AHEAD = 64,
    PURSEBOOK_BILL_ROWS = 64
};

typedef enum { PURSEBOOK_NO_PERIOD = 0, PURSEBOOK_MONTH, PURSEBOOK_ONCE } pursebook_period;

typedef struct pursebook_purse {
    uint64_t purse;
    uint64_t parent;
    uint64_t limit;
    uint64_t used;
    pursebook_period period;
    uint32_t overrun;
} pursebook_purse;

typedef struct pursebook_share {
    uint64_t earlier;
    uint64_t now;
    uint64_t reserved;
} pursebook_share;

typedef struct pursebook_run {
    uint64_t run;
    uint64_t purse;
    uint64_t most;
    pursebook_share own;
    pursebook_share above;
    uint64_t counted_to;
    uint64_t counted_ahead;
    uint64_t ended;
    uint64_t told;
} pursebook_run;

typedef struct pursebook_paid {
    uint64_t purse;
    uint64_t number;
} pursebook_paid;

typedef struct pursebook {
    uint64_t ends;
    uint64_t bills_from;
    int32_t month;
    uint32_t purse_count;
    pursebook_purse purses[PURSEBOOK_PURSES];
    pursebook_run runs[PURSEBOOK_RUN_ROWS];
    pursebook_paid bills[PURSEBOOK_BILL_ROWS];
} pursebook;

_Static_assert(sizeof(pursebook_purse) == 40, "a purse is 40 bytes without a gap");
_Static_assert(sizeof(pursebook_run) == 104, "a run is 104 bytes without a gap");
_Static_assert(sizeof(pursebook) == 15640, "a book is 15,640 bytes without a gap");

typedef struct pursebook_word {
    uint64_t purse;
    uint64_t limit;
    uint64_t time_s;
    uint32_t person;
    pursebook_period period;
} pursebook_word;

typedef struct pursebook_wish {
    uint64_t run;
    uint64_t purse;
    uint64_t most;
    uint64_t time_s;
} pursebook_wish;

typedef struct pursebook_answer {
    uint64_t run;
    uint64_t number;
    uint64_t amount;
    uint64_t time_s;
} pursebook_answer;

typedef struct pursebook_bill {
    uint64_t purse;
    uint64_t number;
    uint64_t amount;
    uint64_t until_us;
    uint64_t time_s;
} pursebook_bill;

typedef struct pursebook_end {
    uint64_t run;
    uint64_t time_s;
    bool had_job;
} pursebook_end;

typedef enum {
    PURSEBOOK_UNKNOWN = 0,
    PURSEBOOK_OPEN,
    PURSEBOOK_ABOVE_RESERVATION,
    PURSEBOOK_ABOVE_LIMIT,
    PURSEBOOK_PARENT_CLOSED
} pursebook_state;

typedef struct pursebook_view {
    uint64_t limit;
    uint64_t used;
    uint64_t reserved;
    uint64_t own_room;
    uint64_t room;
    pursebook_state state;
} pursebook_view;

typedef enum {
    PURSEBOOK_APPLIED = 0,
    PURSEBOOK_APPLIED_AND_CLOSED,
    PURSEBOOK_REPEATED,
    PURSEBOOK_INCOMPLETE,
    PURSEBOOK_PURSE_KNOWN,
    PURSEBOOK_PURSES_FULL,
    PURSEBOOK_NO_SUCH_PARENT,
    PURSEBOOK_PARENT_HAS_PARENT,
    PURSEBOOK_NO_SUCH_PURSE,
    PURSEBOOK_NO_PERSON,
    PURSEBOOK_NO_SUCH_PERIOD,
    PURSEBOOK_NO_SUCH_LIMIT,
    PURSEBOOK_NO_SUCH_TIME,
    PURSEBOOK_RUN_KNOWN,
    PURSEBOOK_RUNS_FULL,
    PURSEBOOK_CLOSED,
    PURSEBOOK_NO_ROOM,
    PURSEBOOK_PARENT_STOPS,
    PURSEBOOK_NO_SUCH_RUN,
    PURSEBOOK_RUN_ENDED,
    PURSEBOOK_ANSWERS_MISSING,
    PURSEBOOK_BILL_TOO_OLD
} pursebook_rc;

__attribute__((warn_unused_result)) pursebook_rc pursebook_name(pursebook *book, uint64_t purse, uint64_t parent);
__attribute__((warn_unused_result)) pursebook_rc pursebook_limit(pursebook *book, const pursebook_word *word);
__attribute__((warn_unused_result)) pursebook_rc pursebook_reserve(pursebook *book, const pursebook_wish *wish);
__attribute__((warn_unused_result)) pursebook_rc pursebook_use(pursebook *book, const pursebook_answer *answer);
__attribute__((warn_unused_result)) pursebook_rc pursebook_note(pursebook *book, const pursebook_bill *bill);
__attribute__((warn_unused_result)) pursebook_rc pursebook_release(pursebook *book, const pursebook_end *end);
__attribute__((warn_unused_result)) pursebook_view pursebook_look(const pursebook *book, uint64_t purse, uint64_t time_s);

#endif
