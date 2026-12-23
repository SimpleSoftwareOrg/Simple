#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_ORDER_EVENTS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_ORDER_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    RUN_ASKED_BYTES = 32,
    RUN_ANSWERED_BYTES = 24,
    RUN_DISCARD_WANTED_BYTES = 8,
    RUN_DISCARDED_BYTES = 16,
    RUN_ISSUES_WANTED_BYTES = 8,
    RUN_ISSUES_LISTED_BYTES = 8,
    RUN_ISSUES_FAILED_BYTES = 8,
    RUN_LIMIT_BYTES = 8,
    RUN_ASKED_RESERVED = 6,
    RUN_DISCARDED_RESERVED = 7,
    RUN_ISSUES_FAILED_RESERVED = 7,
    RUN_LIMIT_RESERVED = 7
};

enum { RUN_ASKED_WALL_DEFAULT_MS = 3600000, RUN_ASKED_WALL_MAX_MS = 3600000, RUN_ISSUES_TEXT_MAX = 8192 };

enum {
    RUN_VERB_START = 1,
    RUN_VERB_STOP = 2,
    RUN_VERB_PUBLISH = 3,
    RUN_VERB_DISCARD = 4,
    RUN_VERB_RETRY = 5,
    RUN_VERB_ISSUES = 6
};

enum { RUN_SOURCE_SCREEN = 1, RUN_SOURCE_TOOL = 2 };

enum {
    RUN_ANSWER_TAKEN = 1,
    RUN_ANSWER_BUSY = 2,
    RUN_ANSWER_UNKNOWN_RUN = 3,
    RUN_ANSWER_WRONG_STATE = 4,
    RUN_ANSWER_BAD_ISSUE = 5,
    RUN_ANSWER_REFUSED = 6,
    RUN_ANSWER_BAD_LIMIT = 7,
    RUN_ANSWER_UNREAD = 8
};

enum {
    RUN_WHY_BAD = 1,
    RUN_WHY_TAKEN = 2,
    RUN_WHY_FULL = 3,
    RUN_WHY_REFUSED = 4,
    RUN_WHY_EXIT = 5,
    RUN_WHY_ENDED = 6,
    RUN_WHY_OUTPUT = 7,
    RUN_WHY_CONTENT = 8,
    RUN_WHY_STORE = 9,
    RUN_WHY_DIFFERENT = 10,
    RUN_WHY_PIECES = 11,
    RUN_WHY_BRANCH = 12,
    RUN_WHY_SECRET = 13,
    RUN_WHY_UNCHECKED = 14
};

enum { RUN_DISCARDED_DONE = 0 };

enum { RUN_RUNS_DEFAULT = 1, RUN_RUNS_MAX = 2 };

typedef struct run_asked {
    uint64_t call_seq;
    uint64_t run_id;
    uint32_t issue;
    uint32_t wall_limit_ms;
    uint8_t verb;
    uint8_t source;
    uint8_t reserved[RUN_ASKED_RESERVED];
} run_asked;

typedef struct run_answered {
    uint64_t call_seq;
    uint64_t run_id;
    uint32_t issue;
    uint8_t verb;
    uint8_t source;
    uint8_t answer;
    uint8_t reserved;
} run_answered;

typedef struct run_discard_wanted {
    uint64_t run_id;
} run_discard_wanted;

typedef struct run_discarded {
    uint64_t run_id;
    uint8_t reason;
    uint8_t reserved[RUN_DISCARDED_RESERVED];
} run_discarded;

typedef struct run_issues_wanted {
    uint64_t ask_seq;
} run_issues_wanted;

typedef struct run_issues_listed {
    uint32_t count;
    uint32_t text_bytes;
} run_issues_listed;

typedef struct run_issues_failed {
    uint8_t reason;
    uint8_t reserved[RUN_ISSUES_FAILED_RESERVED];
} run_issues_failed;

typedef struct run_limit {
    uint8_t runs;
    uint8_t reserved[RUN_LIMIT_RESERVED];
} run_limit;

_Static_assert(sizeof(run_limit) == RUN_LIMIT_BYTES, "run.limit is 8 bytes");
_Static_assert(sizeof(run_asked) == RUN_ASKED_BYTES, "run.asked is 32 bytes");
_Static_assert(offsetof(run_asked, verb) == 24, "run.asked.verb at 24");
_Static_assert(sizeof(run_answered) == RUN_ANSWERED_BYTES, "run.answered is 24 bytes");
_Static_assert(offsetof(run_answered, answer) == 22, "run.answered.answer at 22");
_Static_assert(sizeof(run_discard_wanted) == RUN_DISCARD_WANTED_BYTES, "run.discard.wanted is 8 bytes");
_Static_assert(sizeof(run_discarded) == RUN_DISCARDED_BYTES, "run.discarded is 16 bytes");
_Static_assert(offsetof(run_discarded, reason) == 8, "run.discarded.reason at 8");
_Static_assert(sizeof(run_issues_wanted) == RUN_ISSUES_WANTED_BYTES, "run.issues.wanted is 8 bytes");
_Static_assert(sizeof(run_issues_listed) == RUN_ISSUES_LISTED_BYTES, "run.issues.listed is 8 bytes");
_Static_assert(offsetof(run_issues_listed, text_bytes) == 4, "run.issues.listed.text_bytes at 4");
_Static_assert(sizeof(run_issues_failed) == RUN_ISSUES_FAILED_BYTES, "run.issues.failed is 8 bytes");
_Static_assert(offsetof(run_issues_failed, reserved) == 1, "run.issues.failed.reserved at 1");

extern const ev_entry run_asked_entry;
extern const ev_entry run_answered_entry;
extern const ev_entry run_discard_wanted_entry;
extern const ev_entry run_discarded_entry;
extern const ev_entry run_issues_wanted_entry;
extern const ev_entry run_issues_listed_entry;
extern const ev_entry run_issues_failed_entry;
extern const ev_entry run_limit_entry;

#endif
