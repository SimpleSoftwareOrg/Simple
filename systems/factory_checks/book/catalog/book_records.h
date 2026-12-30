#ifndef SYSTEMS_FACTORY_CHECKS_BOOK_CATALOG_BOOK_RECORDS_H
#define SYSTEMS_FACTORY_CHECKS_BOOK_CATALOG_BOOK_RECORDS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    BOOK_KNOWN_BYTES = 80,
    BOOK_COUNTED_BYTES = 32,
    BOOK_COUNTED_ROW_BYTES = 88,
    BOOK_MISSED_BYTES = 72,
    BOOK_MOVED_BYTES = 144,
    BOOK_NOISY_BYTES = 48,
    BOOK_STAGE_SET_BYTES = 24,
    BOOK_CORNER_BYTES = 16,
    BOOK_GONE_BYTES = 24,
    BOOK_GONE_ROW_BYTES = 24,
    BOOK_HANDED_BYTES = 120,
    BOOK_PART_TAKEN_BYTES = 56,
    BOOK_LIST_ANSWERED_BYTES = 64,
    BOOK_LOOKED_BYTES = 32,
    BOOK_HELD_ROW_BYTES = 16
};

enum { BOOK_DIGEST_BYTES = 32, BOOK_GIT_BYTES = 20, BOOK_NAME_MOST = 160, BOOK_PATH_MOST = 200, BOOK_LINES_MOST = 65535 };

enum { BOOK_ROWS_MOST = 700, BOOK_GONE_MOST = 2048, BOOK_HELD_MOST = 256, BOOK_PART_LINES = 64 };

enum { BOOK_EVERY_CORNER = 0, BOOK_WHOLE_TREE = 1 };

enum { BOOK_CERTAIN = 1000000, BOOK_EVERY_EDIT = 1000 };

enum { BOOK_TRIAL = 1, BOOK_ALWAYS = 2, BOOK_REMOVED = 3, BOOK_DRAWN = 4 };

enum { BOOK_YES_NONE = 0, BOOK_YES_COMMIT = 1 };

enum {
    BOOK_GROUP_NOT_KNOWN = 0,
    BOOK_GROUP_NONE = 1,
    BOOK_GROUP_SECURITY = 2,
    BOOK_GROUP_MEMORY = 3,
    BOOK_GROUP_LOST_DATA = 4,
    BOOK_GROUP_SECRETS = 5,
    BOOK_GROUP_SANDBOX = 6,
    BOOK_GROUP_OLD_LOGS = 7,
    BOOK_GROUP_WAY_BACK = 8,
    BOOK_GROUP_INCIDENT = 9
};

enum {
    BOOK_KIND_NOT_SAID = 0,
    BOOK_KIND_TEST = 1,
    BOOK_KIND_STORED_CASES = 2,
    BOOK_KIND_RANDOM_INPUT = 3,
    BOOK_KIND_LOCK = 4,
    BOOK_KIND_BORDER = 5,
    BOOK_KIND_END_TO_END = 6,
    BOOK_KIND_HOUSE_RULE = 7,
    BOOK_KIND_GATE = 8
};

enum { BOOK_MISSED_LATER = 1, BOOK_MISSED_OLD_TREE = 2, BOOK_MISSED_BY_PERSON = 3, BOOK_MISSED_UNNAMED = 4 };

enum { BOOK_TREE_GIT = 1, BOOK_TREE_GIT_LONG = 2, BOOK_TREE_ROWS = 3 };

enum {
    BOOK_MOVED_QUIET = 1,
    BOOK_MOVED_MISSED = 2,
    BOOK_MOVED_RED_BEFORE_GOOD = 3,
    BOOK_MOVED_RED_DRAWN = 4,
    BOOK_MOVED_TRIAL_GOOD = 5,
    BOOK_MOVED_LIST = 6,
    BOOK_MOVED_SET_BACK = 7,
    BOOK_MOVED_OTHER_VERSION = 8,
    BOOK_MOVED_PROTECTED = 9,
    BOOK_MOVED_OTHER_SHARE = 10,
    BOOK_MOVED_SHARE_REFUSED = 11
};

enum { BOOK_BY_RULE = 1, BOOK_BY_LIST = 2, BOOK_BY_HAND = 3 };

enum { BOOK_NOISY_FALSE_ALARMS = 1, BOOK_NOISY_UNSTEADY = 2, BOOK_NOISY_TRIAL = 3 };

enum { BOOK_STAGE_RECORD = 1, BOOK_STAGE_REPAIR = 2, BOOK_STAGE_ADD = 3, BOOK_STAGE_SWITCH = 4 };

enum { BOOK_COMMIT_NONE = 0, BOOK_COMMIT_GIT = 1, BOOK_COMMIT_GIT_LONG = 2 };

enum { BOOK_LIST_CHECKS = 1, BOOK_LIST_FIGURES = 2, BOOK_LIST_SLIPS = 3, BOOK_LIST_BACK = 4, BOOK_LIST_STAGE = 5 };

enum { BOOK_LIST_TAKEN = 1, BOOK_LIST_SAME = 2, BOOK_LIST_REFUSED = 3 };

enum {
    BOOK_REASON_NONE = 0,
    BOOK_REASON_NOT_READABLE = 1,
    BOOK_REASON_NO_YES = 2,
    BOOK_REASON_SMALLER = 3,
    BOOK_REASON_ORDER = 4,
    BOOK_REASON_TOO_MANY_GONE = 5,
    BOOK_REASON_OLDER = 6,
    BOOK_REASON_OTHER_OPEN = 7,
    BOOK_REASON_NO_TEXT = 8,
    BOOK_REASON_PROJECT = 9,
    BOOK_REASON_CORNER = 10,
    BOOK_REASON_STAGE = 11,
    BOOK_REASON_SERIES = 12,
    BOOK_REASON_TO_COME = 13
};

typedef struct book_known {
    uint64_t check;
    uint64_t version;
    uint64_t yes;
    uint64_t instead;
    uint8_t proof[BOOK_DIGEST_BYTES];
    uint32_t project;
    uint16_t name_bytes;
    uint8_t group;
    uint8_t kind;
    uint8_t state;
    uint8_t yes_form;
    uint16_t later_2;
    uint32_t later_4;
} book_known;

typedef struct book_counted_row {
    uint64_t check;
    uint64_t version;
    uint64_t cpu_ms;
    uint64_t wait_ms;
    uint32_t runs;
    uint32_t reds;
    uint32_t catches;
    uint32_t false_alarms;
    uint32_t unsteady;
    uint32_t given_up;
    uint32_t left_out;
    uint32_t not_run;
    uint32_t wait_timed;
    uint32_t cpu_timed;
    uint32_t began;
    uint32_t last;
    uint16_t corner;
    uint16_t later_2;
    uint32_t later_4;
} book_counted_row;

typedef struct book_counted {
    uint64_t handed;
    uint32_t project;
    uint32_t series;
    uint32_t first_day;
    uint32_t last_day;
    uint16_t rows;
    uint16_t part;
    uint16_t parts;
    uint16_t later_2;
} book_counted;

typedef struct book_missed {
    uint64_t check;
    uint64_t version;
    uint64_t fault;
    uint8_t tree[BOOK_DIGEST_BYTES];
    uint32_t project;
    uint32_t day;
    uint16_t corner;
    uint8_t how;
    uint8_t tree_form;
    uint32_t later_4;
} book_missed;

typedef struct book_moved {
    uint64_t check;
    uint64_t version;
    uint8_t proof[BOOK_DIGEST_BYTES];
    uint64_t yes;
    uint64_t run;
    uint64_t cpu_ms;
    uint64_t wait_ms;
    uint32_t wait_timed;
    uint32_t cpu_timed;
    uint32_t runs;
    uint32_t reds;
    uint32_t catches;
    uint32_t false_alarms;
    uint32_t unsteady;
    uint32_t misses;
    uint32_t began;
    uint32_t most;
    uint32_t project;
    uint32_t person;
    uint16_t corner;
    uint16_t share;
    uint16_t rule;
    uint8_t from;
    uint8_t to_state;
    uint8_t why;
    uint8_t by_whom;
    uint8_t yes_form;
    uint8_t later_1;
    uint32_t later_4;
} book_moved;

typedef struct book_noisy {
    uint64_t check;
    uint64_t version;
    uint32_t project;
    uint32_t runs;
    uint32_t reds;
    uint32_t ended;
    uint32_t false_alarms;
    uint32_t unsteady;
    uint16_t corner;
    uint8_t why;
    uint8_t later_1;
    uint32_t later_4;
} book_noisy;

typedef struct book_stage_set {
    uint64_t yes;
    uint32_t project;
    uint32_t day;
    uint8_t stage;
    uint8_t yes_form;
    uint16_t later_2;
    uint32_t later_4;
} book_stage_set;

typedef struct book_corner {
    uint32_t project;
    uint16_t corner;
    uint16_t path_bytes;
    uint64_t later_8;
} book_corner;

typedef struct book_gone_row {
    uint64_t check;
    uint64_t went_to;
    uint8_t why;
    uint8_t later[7];
} book_gone_row;

typedef struct book_gone {
    uint64_t handed;
    uint64_t yes;
    uint32_t project;
    uint16_t rows;
    uint8_t yes_form;
    uint8_t later_1;
} book_gone;

typedef struct book_handed {
    uint8_t list[BOOK_DIGEST_BYTES];
    uint8_t commit[BOOK_DIGEST_BYTES];
    uint64_t bytes;
    uint64_t made_us;
    uint64_t run;
    uint32_t lines;
    uint32_t project;
    uint32_t person;
    uint32_t series;
    uint32_t first_day;
    uint32_t last_day;
    uint8_t what;
    uint8_t commit_form;
    uint16_t piece;
    uint16_t pieces;
    uint16_t later_2;
} book_handed;

typedef struct book_part_taken {
    uint8_t list[BOOK_DIGEST_BYTES];
    uint64_t handed;
    uint32_t first;
    uint32_t lines;
    uint16_t part;
    uint16_t parts;
    uint8_t what;
    uint8_t later[3];
} book_part_taken;

typedef struct book_list_answered {
    uint8_t list[BOOK_DIGEST_BYTES];
    uint64_t handed;
    uint32_t lines;
    uint32_t taken;
    uint32_t left_out;
    uint32_t bad_line;
    uint32_t gone;
    uint8_t what;
    uint8_t result;
    uint8_t reason;
    uint8_t later_1;
} book_list_answered;

typedef struct book_held_row {
    uint64_t check;
    uint16_t corner;
    uint16_t later_2;
    uint32_t later_4;
} book_held_row;

typedef struct book_looked {
    uint64_t list;
    uint32_t day;
    uint32_t next;
    uint32_t looked;
    uint16_t moved;
    uint16_t noisy;
    uint16_t held;
    uint16_t rule;
    uint32_t later_4;
} book_looked;

_Static_assert(sizeof(book_known) == BOOK_KNOWN_BYTES, "book.known is 80 bytes");
_Static_assert(sizeof(book_counted) == BOOK_COUNTED_BYTES, "book.counted is 32 bytes");
_Static_assert(sizeof(book_counted_row) == BOOK_COUNTED_ROW_BYTES, "a row of book.counted is 88 bytes");
_Static_assert(sizeof(book_missed) == BOOK_MISSED_BYTES, "book.missed is 72 bytes");
_Static_assert(sizeof(book_moved) == BOOK_MOVED_BYTES, "book.moved is 144 bytes");
_Static_assert(sizeof(book_noisy) == BOOK_NOISY_BYTES, "book.noisy is 48 bytes");
_Static_assert(sizeof(book_stage_set) == BOOK_STAGE_SET_BYTES, "book.stage_set is 24 bytes");
_Static_assert(sizeof(book_corner) == BOOK_CORNER_BYTES, "book.corner is 16 bytes");
_Static_assert(sizeof(book_gone) == BOOK_GONE_BYTES, "book.gone is 24 bytes");
_Static_assert(sizeof(book_gone_row) == BOOK_GONE_ROW_BYTES, "a row of book.gone is 24 bytes");
_Static_assert(sizeof(book_handed) == BOOK_HANDED_BYTES, "book.handed is 120 bytes");
_Static_assert(sizeof(book_part_taken) == BOOK_PART_TAKEN_BYTES, "book.part_taken is 56 bytes");
_Static_assert(sizeof(book_list_answered) == BOOK_LIST_ANSWERED_BYTES, "book.list_answered is 64 bytes");
_Static_assert(sizeof(book_looked) == BOOK_LOOKED_BYTES, "book.looked is 32 bytes");
_Static_assert(sizeof(book_held_row) == BOOK_HELD_ROW_BYTES, "a row of book.looked is 16 bytes");

extern const ev_entry book_known_entry;
extern const ev_entry book_counted_entry;
extern const ev_entry book_missed_entry;
extern const ev_entry book_moved_entry;
extern const ev_entry book_noisy_entry;
extern const ev_entry book_stage_set_entry;
extern const ev_entry book_corner_entry;
extern const ev_entry book_gone_entry;
extern const ev_entry book_handed_entry;
extern const ev_entry book_part_taken_entry;
extern const ev_entry book_list_answered_entry;
extern const ev_entry book_looked_entry;

#endif
