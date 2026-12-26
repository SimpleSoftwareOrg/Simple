#ifndef LIB_MOD_BUILDWORK_CATALOG_BUILDWORK_CATALOG_H
#define LIB_MOD_BUILDWORK_CATALOG_BUILDWORK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    BUILDWORK_ASKED_BYTES = 256,
    BUILDWORK_JOINED_BYTES = 24,
    BUILDWORK_FIT_WANTED_BYTES = 32,
    BUILDWORK_ANSWERED_BYTES = 248,
    BUILDWORK_RED_BYTES = 16,
    BUILDWORK_CANCELLED_BYTES = 24,
    BUILDWORK_TOLD_BYTES = 40,
    BUILDWORK_WITHDRAWN_BYTES = 112,
    BUILDWORK_PROOF_ASKED_BYTES = 104,
    BUILDWORK_PROOF_ROW_BYTES = 56,
    BUILDWORK_PROOF_ANSWERED_BYTES = 40,
    BUILDWORK_NIGHT_JUDGED_BYTES = 96,
    BUILDWORK_RETURNED_BYTES = 88,
    BUILDWORK_LIST_TAKEN_BYTES = 56
};

enum { BUILDWORK_DIGEST_BYTES = 32, BUILDWORK_NAME_MOST = 160, BUILDWORK_QUESTION_MOST = 8192 };

enum { BUILDWORK_REDS_MOST = 64, BUILDWORK_REDS_ROOM = 256, BUILDWORK_PROOFS_MOST = 32, BUILDWORK_PROOFS_ROOM = 64 };

enum { BUILDWORK_PARTS_MOST = 3, BUILDWORK_TRIES_MOST = 16, BUILDWORK_WAITING_MOST = 16, BUILDWORK_REPEATS_MOST = 3 };

enum { BUILDWORK_KIND_FOLDER = 1, BUILDWORK_KIND_PARENTS = 2, BUILDWORK_KIND_WHOLE = 3, BUILDWORK_KIND_REQUIRED = 4 };

enum { BUILDWORK_USE_LOOK = 1, BUILDWORK_USE_LAND = 2 };

enum { BUILDWORK_MODE_RELEASE = 1, BUILDWORK_MODE_SANITIZER = 2, BUILDWORK_MODE_FUZZ = 4, BUILDWORK_MODES_ALL = 7 };

enum {
    BUILDWORK_WHY_FOLDERS = 1,
    BUILDWORK_WHY_PARENTS = 2,
    BUILDWORK_WHY_LATEST = 3,
    BUILDWORK_WHY_DONE = 4,
    BUILDWORK_WHY_BEFORE = 5,
    BUILDWORK_WHY_PROOF = 6,
    BUILDWORK_WHY_LANDING = 7,
    BUILDWORK_WHY_NIGHT = 8,
    BUILDWORK_WHY_DIFFERS = 9,
    BUILDWORK_WHY_PERSON = 10
};

enum { BUILDWORK_HELPS_NOBODY = 0, BUILDWORK_HELPS_LIST = 1, BUILDWORK_HELPS_PART = 2 };

enum {
    BUILDWORK_CHANGED_PRODUCT = 1,
    BUILDWORK_CHANGED_TEST = 2,
    BUILDWORK_CHANGED_BUILD_FILE = 4,
    BUILDWORK_CHANGED_CHECK = 8,
    BUILDWORK_CHANGED_EXCEPTION = 16,
    BUILDWORK_CHANGED_OTHER = 32,
    BUILDWORK_CHANGED_ALL = 63
};

enum { BUILDWORK_GREEN = 1, BUILDWORK_RED = 2, BUILDWORK_NOT_PROVEN = 3, BUILDWORK_MACHINE_FAULT = 4 };

enum {
    BUILDWORK_REASON_OTHER_IMAGE = 1,
    BUILDWORK_REASON_OTHER_ENGINE = 2,
    BUILDWORK_REASON_FEWER_TARGETS = 3,
    BUILDWORK_REASON_OTHER_QUESTION = 4,
    BUILDWORK_REASON_OTHER_CLASS = 5,
    BUILDWORK_REASON_QUICK_FOR_LANDING = 6,
    BUILDWORK_REASON_FOLDER_FOR_LANDING = 7,
    BUILDWORK_REASON_NOTHING_TOUCHED = 8,
    BUILDWORK_REASON_NOTHING_REQUIRED = 9,
    BUILDWORK_REASON_NOT_COVERED = 10,
    BUILDWORK_REASON_CHECK_MISSING = 11,
    BUILDWORK_REASON_NOT_CLAIMED = 12,
    BUILDWORK_REASON_NOT_FRESH = 13
};

enum { BUILDWORK_LEVEL_REHEARSAL = 1, BUILDWORK_LEVEL_SHARED_MACHINE = 2, BUILDWORK_LEVEL_CLEAN_MACHINE = 3 };

enum { BUILDWORK_CLASS_QUICK = 1, BUILDWORK_CLASS_JUDGE = 2 };

enum { BUILDWORK_MADE_NOW = 1, BUILDWORK_MADE_FROM_BOOK = 2, BUILDWORK_MADE_OF_PARTS = 3, BUILDWORK_MADE_BY_NOBODY = 4 };

enum {
    BUILDWORK_FAULT_SAID_BY_ENGINE = 1,
    BUILDWORK_FAULT_NO_ROOM = 2,
    BUILDWORK_FAULT_GIVEN_UP = 3,
    BUILDWORK_FAULT_REFUSED = 4,
    BUILDWORK_FAULT_NOT_READABLE = 5,
    BUILDWORK_FAULT_TIME_OVER = 6
};

enum {
    BUILDWORK_STATUS_NOT_SAID = 0,
    BUILDWORK_STATUS_FAILED = 1,
    BUILDWORK_STATUS_CRASHED = 2,
    BUILDWORK_STATUS_TIME_OVER = 3,
    BUILDWORK_STATUS_NOT_BUILT = 4,
    BUILDWORK_STATUS_OF_GATE = 5
};

enum {
    BUILDWORK_ENDS_NEWER_EDIT = 1,
    BUILDWORK_ENDS_CLOSED = 2,
    BUILDWORK_ENDS_NOT_NEEDED = 3,
    BUILDWORK_ENDS_NO_ROOM = 4,
    BUILDWORK_ENDS_TOO_MANY_WAIT = 5,
    BUILDWORK_ENDS_STOPPED = 6,
    BUILDWORK_ENDS_TAKEN_BACK = 7
};

enum { BUILDWORK_TELLS_ANSWERED = 1, BUILDWORK_TELLS_FITTED = 2, BUILDWORK_TELLS_WITHDRAWN = 3, BUILDWORK_TELLS_PROOF = 4 };

enum {
    BUILDWORK_SAID_GREEN = 1,
    BUILDWORK_SAID_RED = 2,
    BUILDWORK_SAID_NOT_ON_LATEST = 3,
    BUILDWORK_SAID_RED_BEFORE = 4,
    BUILDWORK_SAID_BOTH_CHANGED = 5,
    BUILDWORK_SAID_NOT_PROVEN = 6,
    BUILDWORK_SAID_MACHINE_FAULT = 7,
    BUILDWORK_SAID_NO_LONGER_COUNTS = 8,
    BUILDWORK_SAID_PROOF = 9
};

enum { BUILDWORK_DOUBT_FRESH = 1, BUILDWORK_DOUBT_PERSON = 2 };

enum {
    BUILDWORK_FITS = 1,
    BUILDWORK_FITS_NOT_THERE = 2,
    BUILDWORK_FITS_TWICE = 3,
    BUILDWORK_FITS_NO_FILE = 4,
    BUILDWORK_FITS_SAME_TEXT = 5,
    BUILDWORK_FITS_NO_TEST = 6
};

enum {
    BUILDWORK_PROOF = 1,
    BUILDWORK_PROOF_ALL_GREEN = 2,
    BUILDWORK_PROOF_NOT_BUILT = 3,
    BUILDWORK_PROOF_DOES_NOT_FIT = 4,
    BUILDWORK_PROOF_OTHER_TESTS = 5,
    BUILDWORK_PROOF_TOO_MANY_REDS = 6,
    BUILDWORK_PROOF_CANNOT_SAY = 7,
    BUILDWORK_PROOF_OVERTAKEN = 8,
    BUILDWORK_PROOF_RED_BEFORE = 9,
    BUILDWORK_PROOF_BEFORE_NOT_KNOWN = 10,
    BUILDWORK_PROOF_NO_TEST = 11
};

enum {
    BUILDWORK_NIGHT_SAME = 1,
    BUILDWORK_NIGHT_DIFFERS = 2,
    BUILDWORK_NIGHT_UNSTEADY = 3,
    BUILDWORK_NIGHT_NOT_DONE = 4,
    BUILDWORK_NIGHT_NOTHING = 5
};

enum { BUILDWORK_TAKEN_TO_BUILD = 1, BUILDWORK_TAKEN_TO_REPEAT = 2 };

typedef struct buildwork_asked {
    uint8_t key[BUILDWORK_DIGEST_BYTES];
    uint8_t tree[BUILDWORK_DIGEST_BYTES];
    uint8_t question[BUILDWORK_DIGEST_BYTES];
    uint8_t required[BUILDWORK_DIGEST_BYTES];
    uint8_t asker[BUILDWORK_DIGEST_BYTES];
    uint64_t workspace;
    uint64_t edit;
    uint64_t version;
    uint64_t against;
    uint64_t serves;
    uint64_t first_try;
    uint64_t answer_to;
    uint64_t work;
    uint32_t project;
    uint32_t person;
    uint32_t day;
    uint16_t question_bytes;
    uint8_t kind;
    uint8_t use;
    uint8_t modes;
    uint8_t part;
    uint8_t parts;
    uint8_t why;
    uint8_t try;
    uint8_t fresh;
    uint8_t helps;
    uint8_t changed;
    uint32_t targets;
    uint32_t not_machines;
} buildwork_asked;

typedef struct buildwork_joined {
    uint64_t asked;
    uint64_t with;
    uint8_t waiting;
    uint8_t spare[7];
} buildwork_joined;

typedef struct buildwork_fit_wanted {
    uint64_t workspace;
    uint64_t edit;
    uint64_t version;
    uint64_t spare;
} buildwork_fit_wanted;

typedef struct buildwork_red {
    uint64_t check;
    uint8_t status;
    uint8_t modes;
    uint8_t machine;
    uint8_t spare[5];
} buildwork_red;

typedef struct buildwork_answered {
    uint8_t key[BUILDWORK_DIGEST_BYTES];
    uint8_t answer[BUILDWORK_DIGEST_BYTES];
    uint8_t details[BUILDWORK_DIGEST_BYTES];
    uint8_t engine[BUILDWORK_DIGEST_BYTES];
    uint8_t image[BUILDWORK_DIGEST_BYTES];
    uint64_t asked;
    uint64_t repeats;
    uint64_t work;
    uint64_t peak_bytes;
    uint32_t required;
    uint32_t covered;
    uint32_t red;
    uint32_t ran;
    uint32_t stored;
    uint32_t touched;
    uint32_t waited_ms;
    uint32_t first_red_ms;
    uint32_t ended_ms;
    uint32_t project;
    uint16_t reds;
    uint8_t checks;
    uint8_t verdict;
    uint8_t reason;
    uint8_t level;
    uint8_t engine_class;
    uint8_t made;
    uint8_t fault;
    uint8_t kind;
    uint8_t use;
    uint8_t fresh;
    uint8_t tries;
    uint8_t machine;
    uint8_t why;
    uint8_t spare;
} buildwork_answered;

typedef struct buildwork_cancelled {
    uint64_t asked;
    uint64_t edit;
    uint8_t why;
    uint8_t spare[7];
} buildwork_cancelled;

typedef struct buildwork_told {
    uint64_t workspace;
    uint64_t call;
    uint64_t about;
    uint64_t edit;
    uint8_t what;
    uint8_t said;
    uint8_t spare[6];
} buildwork_told;

typedef struct buildwork_withdrawn {
    uint64_t first;
    uint64_t last;
    uint64_t witness;
    uint64_t night;
    uint8_t engine[BUILDWORK_DIGEST_BYTES];
    uint8_t image[BUILDWORK_DIGEST_BYTES];
    uint32_t person;
    uint32_t project;
    uint8_t why;
    uint8_t running;
    uint8_t spare[6];
} buildwork_withdrawn;

typedef struct buildwork_proof_row {
    uint8_t tree[BUILDWORK_DIGEST_BYTES];
    uint64_t path;
    uint64_t test;
    uint8_t fits;
    uint8_t spare[7];
} buildwork_proof_row;

typedef struct buildwork_proof_asked {
    uint8_t list[BUILDWORK_DIGEST_BYTES];
    uint8_t tree[BUILDWORK_DIGEST_BYTES];
    uint64_t workspace;
    uint64_t edit;
    uint64_t version;
    uint64_t call;
    uint32_t project;
    uint16_t rows;
    uint8_t spare[2];
} buildwork_proof_asked;

typedef struct buildwork_proof_answered {
    uint64_t proof;
    uint64_t answer;
    uint64_t before;
    uint64_t test;
    uint8_t row;
    uint8_t outcome;
    uint8_t spare[6];
} buildwork_proof_answered;

typedef struct buildwork_night_judged {
    uint64_t asked;
    uint64_t answer;
    uint64_t compared;
    uint64_t version;
    uint64_t since;
    uint8_t details[BUILDWORK_DIGEST_BYTES];
    uint32_t day;
    uint32_t project;
    uint32_t differs;
    uint8_t result;
    uint8_t missed;
    uint8_t repeats;
    uint8_t spare_byte;
    uint64_t spare;
} buildwork_night_judged;

typedef struct buildwork_returned {
    uint8_t answer[BUILDWORK_DIGEST_BYTES];
    uint8_t details[BUILDWORK_DIGEST_BYTES];
    uint64_t asked;
    uint64_t own;
    uint64_t spare;
} buildwork_returned;

typedef struct buildwork_list_taken {
    uint8_t list[BUILDWORK_DIGEST_BYTES];
    uint64_t asked;
    uint64_t answered;
    uint8_t what;
    uint8_t round;
    uint8_t spare[6];
} buildwork_list_taken;

_Static_assert(sizeof(buildwork_asked) == BUILDWORK_ASKED_BYTES, "buildwork.asked is 256 bytes");
_Static_assert(sizeof(buildwork_joined) == BUILDWORK_JOINED_BYTES, "buildwork.joined is 24 bytes");
_Static_assert(sizeof(buildwork_fit_wanted) == BUILDWORK_FIT_WANTED_BYTES, "buildwork.fit_wanted is 32 bytes");
_Static_assert(sizeof(buildwork_answered) == BUILDWORK_ANSWERED_BYTES, "buildwork.answered is 248 bytes");
_Static_assert(sizeof(buildwork_red) == BUILDWORK_RED_BYTES, "a row of buildwork.answered is 16 bytes");
_Static_assert(sizeof(buildwork_cancelled) == BUILDWORK_CANCELLED_BYTES, "buildwork.cancelled is 24 bytes");
_Static_assert(sizeof(buildwork_told) == BUILDWORK_TOLD_BYTES, "buildwork.told is 40 bytes");
_Static_assert(sizeof(buildwork_withdrawn) == BUILDWORK_WITHDRAWN_BYTES, "buildwork.withdrawn is 112 bytes");
_Static_assert(sizeof(buildwork_proof_asked) == BUILDWORK_PROOF_ASKED_BYTES, "buildwork.proof_asked is 104 bytes");
_Static_assert(sizeof(buildwork_proof_row) == BUILDWORK_PROOF_ROW_BYTES, "a row of buildwork.proof_asked is 56 bytes");
_Static_assert(sizeof(buildwork_proof_answered) == BUILDWORK_PROOF_ANSWERED_BYTES, "buildwork.proof_answered is 40 bytes");
_Static_assert(sizeof(buildwork_night_judged) == BUILDWORK_NIGHT_JUDGED_BYTES, "buildwork.night_judged is 96 bytes");
_Static_assert(sizeof(buildwork_returned) == BUILDWORK_RETURNED_BYTES, "buildwork.returned is 88 bytes");
_Static_assert(sizeof(buildwork_list_taken) == BUILDWORK_LIST_TAKEN_BYTES, "buildwork.list_taken is 56 bytes");

extern const ev_entry buildwork_asked_entry;
extern const ev_entry buildwork_joined_entry;
extern const ev_entry buildwork_fit_wanted_entry;
extern const ev_entry buildwork_answered_entry;
extern const ev_entry buildwork_cancelled_entry;
extern const ev_entry buildwork_told_entry;
extern const ev_entry buildwork_withdrawn_entry;
extern const ev_entry buildwork_proof_asked_entry;
extern const ev_entry buildwork_proof_answered_entry;
extern const ev_entry buildwork_night_judged_entry;
extern const ev_entry buildwork_returned_entry;
extern const ev_entry buildwork_list_taken_entry;
extern const ev_catalog buildwork_library;

#endif
