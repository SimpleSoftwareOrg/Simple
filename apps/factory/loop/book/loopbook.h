#ifndef APPS_FACTORY_LOOP_BOOK_LOOPBOOK_H
#define APPS_FACTORY_LOOP_BOOK_LOOPBOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/loop/read/loopevent.h"
#include "apps/factory/loop/read/looprules.h"

enum {
    LOOPBOOK_TICKETS = 4096,
    LOOPBOOK_STARTS = 1024,
    LOOPBOOK_SEEN = 4096,
    LOOPBOOK_WORDS = 1024,
    LOOPBOOK_TREES = 1024,
    LOOPBOOK_OLD = 4096,
    LOOPBOOK_RESULTS = 6,
    LOOPBOOK_TOO_MANY_BAD = 4,
    LOOPBOOK_NOT_READY = 3,
    LOOPBOOK_ID_BYTES = 72,
    LOOPBOOK_WHY_BYTES = 1024,
    LOOPBOOK_NOTE_BYTES = 8192,
    LOOPBOOK_WISH_BYTES = 2048,
    LOOPBOOK_ENDS = 10
};

typedef enum loopbook_state {
    LOOPBOOK_NEW = 0,
    LOOPBOOK_ASKED,
    LOOPBOOK_WORKS,
    LOOPBOOK_AGAIN,
    LOOPBOOK_ASIDE,
    LOOPBOOK_READING,
    LOOPBOOK_YES,
    LOOPBOOK_NO,
    LOOPBOOK_PRESSED,
    LOOPBOOK_PULL,
    LOOPBOOK_QUEUED,
    LOOPBOOK_DONE,
    LOOPBOOK_OTHER,
    LOOPBOOK_STATES
} loopbook_state;

typedef struct loopbook_ticket {
    int64_t issue;
    int64_t run;
    int64_t pull;
    int64_t leaves;
    int64_t readers;
    int64_t rerun_at;
    int64_t since;
    int64_t open_run;
    loopbook_state state;
    loopbook_state before;
    looprules_kind kind;
    uint32_t in_a_row;
    uint32_t failures;
    uint32_t conflicts;
    uint32_t nos;
    uint32_t tries;
    uint32_t presses;
    uint32_t queues;
    uint32_t reruns;
    uint32_t machines;
    uint32_t limits;
    uint32_t steps;
    uint32_t ends;
    bool ours;
    bool labels;
    bool closes;
    bool stopping;
    bool found;
    bool read;
    bool red;
    bool leaving;
    bool kept;
    char digest[LOOPBOOK_ID_BYTES];
    char tree[LOOPBOOK_ID_BYTES];
    char base[LOOPBOOK_ID_BYTES];
    char head[LOOPBOOK_ID_BYTES];
    char leaves_head[LOOPBOOK_ID_BYTES];
    char why[LOOPBOOK_WHY_BYTES];
    char note[LOOPBOOK_NOTE_BYTES];
    char wish[LOOPBOOK_WISH_BYTES];
} loopbook_ticket;

typedef struct loopbook_word {
    int64_t issue;
    bool first;
    bool held;
} loopbook_word;

typedef struct loopbook_run {
    int64_t run;
    int64_t issue;
    int64_t over;
    int64_t later;
    uint64_t bytes;
} loopbook_run;

typedef struct loopbook {
    loopbook_ticket ticket[LOOPBOOK_TICKETS];
    int64_t start[LOOPBOOK_STARTS];
    int64_t seen[LOOPBOOK_SEEN];
    loopbook_word word[LOOPBOOK_WORDS];
    int64_t tree[LOOPBOOK_TREES];
    loopbook_run old[LOOPBOOK_OLD];
    int64_t rest;
    int64_t seen_before;
    uint64_t starts;
    uint64_t seen_count;
    uint32_t tickets;
    uint32_t words;
    uint32_t trees;
    uint32_t olds;
    uint32_t results;
    uint32_t not_ready;
    bool bad[LOOPBOOK_RESULTS];
    char halt[LOOPBOOK_WHY_BYTES];
} loopbook;

void loopbook_empty(loopbook *book);
__attribute__((warn_unused_result)) bool loopbook_fold(loopbook *book, const loopevent *event);
__attribute__((warn_unused_result)) loopbook_ticket *loopbook_find(loopbook *book, int64_t issue);
__attribute__((warn_unused_result)) const char *loopbook_state_name(loopbook_state state);
__attribute__((warn_unused_result)) bool loopbook_is_open(const loopbook_ticket *ticket);
__attribute__((warn_unused_result)) bool loopbook_ended_often(const loopbook_ticket *ticket);
__attribute__((warn_unused_result)) uint32_t loopbook_so_far(const loopbook_ticket *ticket, looprules_kind kind);
__attribute__((warn_unused_result)) bool loopbook_too_many_bad(const loopbook *book);
__attribute__((warn_unused_result)) bool loopbook_machine_is_down(const loopbook *book);
__attribute__((warn_unused_result)) bool loopbook_has_seen(const loopbook *book, int64_t run);
__attribute__((warn_unused_result)) int64_t loopbook_late(const loopbook *book, int64_t now, int64_t minutes);
__attribute__((warn_unused_result)) uint32_t loopbook_starts_after(const loopbook *book, int64_t when);
__attribute__((warn_unused_result)) const loopbook_word *loopbook_word_of(const loopbook *book, int64_t issue);
__attribute__((warn_unused_result)) bool loopbook_is_held(const loopbook *book, int64_t issue);

#endif
