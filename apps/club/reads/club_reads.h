#ifndef APPS_CLUB_READS_CLUB_READS_H
#define APPS_CLUB_READS_CLUB_READS_H

#include <stdbool.h>

#include "lib/base/core/str.h"

enum { CLUB_READS_BYTES = 262144, CLUB_READS_ROWS = 4096, CLUB_READS_CALLS = 512, CLUB_READS_WORDS = 64 };

typedef enum club_reads_verdict {
    CLUB_READS_SAME = 0,
    CLUB_READS_SHOWN,
    CLUB_READS_ASK,
    CLUB_READS_NEVER,
    CLUB_READS_BROKEN
} club_reads_verdict;

typedef enum club_reads_change {
    CLUB_READS_CHANGED = 0,
    CLUB_READS_MORE,
    CLUB_READS_MORE_ELSEWHERE,
    CLUB_READS_NEW,
    CLUB_READS_NEW_IN_CASES,
    CLUB_READS_CALL_GONE,
    CLUB_READS_PERSON_GONE,
    CLUB_READS_TAKEN,
    CLUB_READS_ERROR,
    CLUB_READS_ERASED_CHANGED,
    CLUB_READS_ERASED_GONE,
    CLUB_READS_WORD_GONE,
    CLUB_READS_WORD_SEEN,
    CLUB_READS_UNREADABLE
} club_reads_change;

typedef struct club_reads_finding {
    core_str_t person;
    core_str_t call;
    core_str_t row;
    club_reads_verdict verdict;
    club_reads_change change;
} club_reads_finding;

typedef struct club_reads_teller {
    void (*tell)(void *context, const club_reads_finding *finding);
    void *context;
} club_reads_teller;

__attribute__((warn_unused_result)) club_reads_verdict club_reads_compare(core_str_t before, core_str_t after, const club_reads_teller *teller);
__attribute__((warn_unused_result)) const char *club_reads_say(club_reads_change change);

#endif
