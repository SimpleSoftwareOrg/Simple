#ifndef LIB_MOD_WORKTREE_CATALOG_WORKTREE_CATALOG_H
#define LIB_MOD_WORKTREE_CATALOG_WORKTREE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    WORKTREE_DIGEST_BYTES = 32,
    WORKTREE_ID_BYTES_SHORT = 20,
    WORKTREE_ID_BYTES_LONG = 32,
    WORKTREE_FILES_MOST = 65536,
    WORKTREE_FILE_BYTES_MOST = 16777216,
    WORKTREE_PATH_MOST = 255,
    WORKTREE_PIECES_MOST = 4096,
    WORKTREE_ROWS_MOST = 256,
    WORKTREE_ROWS_LOST_MOST = 16
};

enum {
    WORKTREE_FOLDERS_MOST = 16,
    WORKTREE_LIMITS_MOST = 64,
    WORKTREE_PATHS_MOST = 16,
    WORKTREE_BREAKS_MOST = 32,
    WORKTREE_FOLDERS_BYTES_MOST = 8192,
    WORKTREE_LIMIT_BYTES_MOST = 16384,
    WORKTREE_PATHS_BYTES_MOST = 4096,
    WORKTREE_BREAKS_BYTES_MOST = 8192
};

enum {
    WORKTREE_SEAL_ROOM = 40,
    WORKTREE_TEXT_MOST = 61440,
    WORKTREE_ROW_KEY_MOST = 255,
    WORKTREE_ROW_TEXT_MOST = 4096,
    WORKTREE_COMMAND_MOST = 65536,
    WORKTREE_COMMAND_TEXT_MOST = 8192,
    WORKTREE_INPUT_MOST = 8388608,
    WORKTREE_MESSAGE_MOST = 4096,
    WORKTREE_REASON_MOST = 512
};

enum {
    WORKTREE_OPENED_TAIL_MOST = WORKTREE_FOLDERS_BYTES_MOST + WORKTREE_LIMIT_BYTES_MOST,
    WORKTREE_EDITED_TAIL_MOST = WORKTREE_PATH_MOST + WORKTREE_TEXT_MOST + WORKTREE_SEAL_ROOM,
    WORKTREE_ROW_TAIL_MOST = WORKTREE_PATH_MOST + WORKTREE_ROW_KEY_MOST + 2 * WORKTREE_ROW_TEXT_MOST + WORKTREE_SEAL_ROOM,
    WORKTREE_CALLED_TAIL_MOST = WORKTREE_COMMAND_TEXT_MOST + WORKTREE_SEAL_ROOM,
    WORKTREE_DONE_TAIL_MOST = WORKTREE_MESSAGE_MOST + WORKTREE_BREAKS_BYTES_MOST + WORKTREE_SEAL_ROOM
};

enum { WORKTREE_DIGEST_OF_TREEROWS = 1 };

enum { WORKTREE_CALLER_PERSON = 1, WORKTREE_CALLER_PROGRAM = 2 };

enum { WORKTREE_LIMIT_NOT_SAID = 0, WORKTREE_LIMIT_ONLY = 1, WORKTREE_LIMIT_ALL_BUT = 2 };

enum { WORKTREE_RUN_NONE = 0, WORKTREE_RUN_OF_CREW = 1, WORKTREE_RUN_OF_FACTORY = 2 };

enum { WORKTREE_USUAL = 0, WORKTREE_REPAIRS_LATEST = 1, WORKTREE_REPAIRS_PRODUCTION = 2 };

enum {
    WORKTREE_ASKS_FOR = 1,
    WORKTREE_ASKS_TO_GIVE_BACK = 2,
    WORKTREE_ASKS_TO_WITHDRAW = 3,
    WORKTREE_ASKS_YES = 4,
    WORKTREE_ASKS_NO = 5
};

enum {
    WORKTREE_SCOPE_GIVEN = 1,
    WORKTREE_SCOPE_REFUSED = 2,
    WORKTREE_SCOPE_WAITS = 3,
    WORKTREE_SCOPE_GIVEN_BACK = 4,
    WORKTREE_SCOPE_WITHDRAWN = 5
};

enum {
    WORKTREE_SCOPE_TAKEN = 1,
    WORKTREE_SCOPE_OUTSIDE_LIMIT = 2,
    WORKTREE_SCOPE_CLOSED_FOLDER = 3,
    WORKTREE_SCOPE_WAIT_FOR_EACH_OTHER = 4,
    WORKTREE_SCOPE_TOO_MANY_WAIT = 5,
    WORKTREE_SCOPE_TOO_MANY_FOLDERS = 6,
    WORKTREE_SCOPE_BAD_PATH = 7,
    WORKTREE_SCOPE_PERSON_SAID_NO = 8,
    WORKTREE_SCOPE_NO_WORKSPACE = 9,
    WORKTREE_SCOPE_OWN_CHANGES = 10,
    WORKTREE_SCOPE_NO_ROOM = 11,
    WORKTREE_SCOPE_TIME_OVER = 12,
    WORKTREE_SCOPE_RUN_HAS_ONE = 13,
    WORKTREE_SCOPE_NO_VERSION = 14,
    WORKTREE_SCOPE_TOO_LATE = 15,
    WORKTREE_SCOPE_WORK_OUTSIDE = 16,
    WORKTREE_SCOPE_TAKE_OVER_OPEN = 17,
    WORKTREE_SCOPE_NOT_OWNED = 18
};

enum {
    WORKTREE_MODE_GONE = 0,
    WORKTREE_MODE_PLAIN = 1,
    WORKTREE_MODE_EXECUTABLE = 2,
    WORKTREE_MODE_LINK = 3,
    WORKTREE_MODE_REPOSITORY = 4
};

enum { WORKTREE_MADE_BY_WORD = 1, WORKTREE_MADE_BY_SCRIPT = 2, WORKTREE_MADE_BY_MOVE = 3, WORKTREE_MADE_BY_TAKE_OVER = 4 };

enum { WORKTREE_ROW_END = 1, WORKTREE_ROW_LIST = 2, WORKTREE_ROW_SWAP = 3, WORKTREE_ROW_DROP = 4 };

enum { WORKTREE_ROW_SAID = 1, WORKTREE_ROW_TAKEN_BACK = 2, WORKTREE_ROW_LOST = 3, WORKTREE_ROW_IS_THERE = 4 };

enum {
    WORKTREE_ROW_NOT_ASKED = 0,
    WORKTREE_ROW_CHANGED = 1,
    WORKTREE_ROW_SAME = 2,
    WORKTREE_ROW_BAD = 3,
    WORKTREE_ROW_NOT_ONE_LIST = 4,
    WORKTREE_ROW_OPEN_LIST = 5,
    WORKTREE_ROW_NOT_ONCE = 6,
    WORKTREE_ROW_AGAIN = 7,
    WORKTREE_ROW_NO_ROOM = 8
};

enum { WORKTREE_RESULTS_NOT_KNOWN = 0, WORKTREE_RESULTS_STAY = 1, WORKTREE_RESULTS_CHANGE = 2 };

enum { WORKTREE_EDIT_COUNTS = 1, WORKTREE_EDIT_REFUSED = 2 };

enum {
    WORKTREE_EDIT_OTHER_BEFORE = 1,
    WORKTREE_EDIT_TOO_MANY_FILES = 2,
    WORKTREE_EDIT_TOO_MANY_ROWS = 3,
    WORKTREE_EDIT_PIECE_MISSING = 4,
    WORKTREE_EDIT_NOT_NEXT = 5,
    WORKTREE_EDIT_NO_WORKSPACE = 6,
    WORKTREE_EDIT_NO_VERSION = 7,
    WORKTREE_EDIT_STOPPED = 8,
    WORKTREE_EDIT_CONTRADICTS = 9,
    WORKTREE_EDIT_OUTSIDE = 10,
    WORKTREE_EDIT_HAS_SECRET = 11
};

enum { WORKTREE_FITS = 1, WORKTREE_FIT_CLASHES = 2, WORKTREE_FIT_NOT_KNOWN = 3 };

enum { WORKTREE_FIT_NO_VERSION = 1, WORKTREE_FIT_NEWER_EDIT = 2, WORKTREE_FIT_FAILED = 3, WORKTREE_FIT_TOO_LONG = 4 };

enum {
    WORKTREE_CALL_ENDED = 1,
    WORKTREE_CALL_CUT_OFF = 2,
    WORKTREE_CALL_TIME_OVER = 3,
    WORKTREE_CALL_REFUSED = 4,
    WORKTREE_CALL_CLIENT_GONE = 5
};

enum { WORKTREE_CALLED_BEHIND_AT = 3 };

enum { WORKTREE_WHERE_NOT_KNOWN = 0, WORKTREE_IN_OUR_WORDS = 1, WORKTREE_IN_BOX = 2 };

enum {
    WORKTREE_LEFT_EDIT = 1,
    WORKTREE_LEFT_SCOPE = 2,
    WORKTREE_LEFT_DONE = 4,
    WORKTREE_LEFT_ELSEWHERE = 8,
    WORKTREE_LEFT_MOVE = 16,
    WORKTREE_LEFT_ALL = 31
};

enum {
    WORKTREE_OFFER_TAKEN = 1,
    WORKTREE_OFFER_REFUSED = 2,
    WORKTREE_OFFER_HAS_SECRET = 3,
    WORKTREE_OFFER_NOTHING_CHANGED = 4,
    WORKTREE_OFFER_MARKS_LEFT = 5,
    WORKTREE_OFFER_NOT_NOW = 6,
    WORKTREE_OFFER_NO_ANSWER = 7
};

enum { WORKTREE_LINE_LATEST = 1, WORKTREE_LINE_GOOD = 2 };

enum { WORKTREE_FROM_LANDING_ORDER = 1, WORKTREE_FROM_BRANCH = 2 };

enum { WORKTREE_CLOSED_LANDED = 1, WORKTREE_CLOSED_GIVEN_UP = 2, WORKTREE_CLOSED_NOT_OPENED = 3, WORKTREE_CLOSED_GOES_ON = 4 };

enum { WORKTREE_QUIET_BEGINS = 1, WORKTREE_QUIET_OVER = 2 };

enum { WORKTREE_STOPPED_CONTENT = 1, WORKTREE_STOPPED_BLOB = 2, WORKTREE_STOPPED_FILE_DIGEST = 3, WORKTREE_STOPPED_TREE_DIGEST = 4 };

enum { WORKTREE_STOP_BEGINS = 1, WORKTREE_STOP_OVER = 2 };

typedef struct worktree_item {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} worktree_item;

typedef struct worktree_version_read {
    uint64_t bytes;
    uint8_t commit[WORKTREE_DIGEST_BYTES];
    uint8_t tree[WORKTREE_DIGEST_BYTES];
    uint8_t digest[WORKTREE_DIGEST_BYTES];
    uint32_t project;
    uint32_t files;
    uint8_t id_bytes;
    uint8_t digest_form;
    uint8_t why;
    uint8_t spare[5];
} worktree_version_read;

typedef struct worktree_opened {
    uint64_t version;
    uint64_t run;
    uint64_t before;
    worktree_item item;
    uint64_t answer_to;
    uint32_t project;
    uint32_t person;
    uint16_t folders_bytes;
    uint16_t limit_bytes;
    uint8_t folders;
    uint8_t limits;
    uint8_t limit_form;
    uint8_t run_from;
    uint8_t caller;
    uint8_t landing_class;
    uint8_t may_wait;
    uint8_t secret_key;
    uint32_t run_epoch;
} worktree_opened;

typedef struct worktree_scope_asked {
    uint64_t workspace;
    uint64_t call;
    uint64_t request;
    int64_t until_us;
    uint64_t answer_to;
    uint64_t settled;
    uint32_t person;
    uint16_t folders_bytes;
    uint8_t folders;
    uint8_t what;
    uint8_t may_wait;
    uint8_t spare[7];
} worktree_scope_asked;

typedef struct worktree_scope_changed {
    uint64_t workspace;
    uint64_t request;
    uint64_t holder;
    uint64_t answer_to;
    uint64_t settled;
    uint32_t person;
    uint16_t folders_bytes;
    uint8_t folders;
    uint8_t owned;
    uint8_t what;
    uint8_t reason;
    uint8_t hinders;
    uint8_t spare[5];
} worktree_scope_changed;

typedef struct worktree_edited {
    uint64_t workspace;
    uint64_t edit;
    uint64_t call;
    uint32_t place;
    uint32_t removed;
    uint32_t added;
    uint32_t size;
    uint8_t before[WORKTREE_DIGEST_BYTES];
    uint8_t after[WORKTREE_DIGEST_BYTES];
    uint8_t blob[WORKTREE_DIGEST_BYTES];
    uint8_t digest[WORKTREE_DIGEST_BYTES];
    uint16_t path_bytes;
    uint16_t text_bytes;
    uint16_t piece;
    uint8_t last;
    uint8_t mode;
    uint8_t mode_before;
    uint8_t made_by;
    uint8_t seal;
    uint8_t as_version;
    uint8_t taken_out;
    uint8_t spare[3];
} worktree_edited;

typedef struct worktree_row_said {
    uint64_t workspace;
    uint64_t edit;
    uint64_t call;
    uint8_t digest[WORKTREE_DIGEST_BYTES];
    uint32_t row;
    uint16_t path_bytes;
    uint16_t key_bytes;
    uint16_t old_bytes;
    uint16_t new_bytes;
    uint16_t piece;
    uint8_t last;
    uint8_t kind;
    uint8_t state;
    uint8_t code;
    uint8_t seal;
    uint8_t taken_out;
    uint8_t spare[4];
} worktree_row_said;

typedef struct worktree_moved {
    uint64_t workspace;
    uint64_t from_version;
    uint64_t to_version;
    uint64_t edit;
    uint64_t call;
    uint8_t digest[WORKTREE_DIGEST_BYTES];
    uint32_t both_changed;
    uint32_t clashes;
    uint32_t taken;
    uint16_t pieces;
    uint8_t rows_lost;
    uint8_t results;
    uint32_t chosen;
    uint32_t spare;
} worktree_moved;

typedef struct worktree_edit_judged {
    uint64_t workspace;
    uint64_t edit;
    uint64_t call;
    uint64_t version;
    uint8_t digest[WORKTREE_DIGEST_BYTES];
    uint32_t files;
    uint16_t rows;
    uint16_t piece;
    uint8_t result;
    uint8_t reason;
    uint8_t same;
    uint8_t spare[5];
} worktree_edit_judged;

typedef struct worktree_fitted {
    uint64_t workspace;
    uint64_t edit;
    uint64_t version;
    uint64_t wanted;
    uint8_t digest[WORKTREE_DIGEST_BYTES];
    uint32_t clashes;
    uint16_t paths_bytes;
    uint8_t paths;
    uint8_t result;
    uint8_t rows_lost;
    uint8_t reason;
    uint8_t spare[6];
} worktree_fitted;

typedef struct worktree_called {
    uint64_t workspace;
    uint64_t number;
    uint64_t edit;
    uint8_t command_digest[WORKTREE_DIGEST_BYTES];
    uint8_t input_digest[WORKTREE_DIGEST_BYTES];
    uint32_t command_bytes;
    uint32_t input_bytes;
    uint32_t hidden;
    uint16_t text_bytes;
    uint8_t seal;
    uint8_t way;
    uint8_t late;
    uint8_t spare[7];
} worktree_called;

typedef struct worktree_answered {
    uint64_t workspace;
    uint64_t call;
    uint64_t edit;
    uint8_t digest[WORKTREE_DIGEST_BYTES];
    uint32_t milliseconds;
    uint32_t waited_ms;
    uint32_t bytes;
    uint32_t lines;
    int32_t code;
    uint8_t end;
    uint8_t where;
    uint8_t cut;
    uint8_t changed;
    uint8_t kept;
    uint8_t spare_byte[3];
    uint32_t spare;
} worktree_answered;

typedef struct worktree_done_said {
    uint64_t workspace;
    uint64_t edit;
    uint64_t call;
    uint16_t message_bytes;
    uint16_t folders_bytes;
    uint8_t folders;
    uint8_t seal;
    uint8_t spare[2];
} worktree_done_said;

typedef struct worktree_offered {
    uint64_t workspace;
    uint64_t edit;
    uint64_t done;
    uint64_t change;
    uint8_t commit[WORKTREE_DIGEST_BYTES];
    uint16_t reason_bytes;
    uint8_t id_bytes;
    uint8_t result;
    uint32_t change_version;
} worktree_offered;

typedef struct worktree_line_seen {
    uint64_t version;
    uint64_t landing;
    uint32_t project;
    uint8_t line;
    uint8_t source;
    uint8_t doubted;
    uint8_t spare_byte;
    uint32_t spare[2];
} worktree_line_seen;

typedef struct worktree_closed {
    uint64_t workspace;
    uint64_t edit;
    uint64_t landing;
    uint64_t other;
    uint32_t person;
    uint8_t how;
    uint8_t spare[3];
} worktree_closed;

typedef struct worktree_quiet {
    uint64_t workspace;
    int64_t since_us;
    uint8_t state;
    uint8_t spare[7];
} worktree_quiet;

typedef struct worktree_stopped {
    uint64_t workspace;
    uint64_t edit;
    uint8_t digest[WORKTREE_DIGEST_BYTES];
    uint16_t piece;
    uint8_t what;
    uint8_t state;
    uint32_t spare;
} worktree_stopped;

_Static_assert(sizeof(worktree_item) == 16, "worktree_item is 16 bytes");
_Static_assert(sizeof(worktree_version_read) == 120, "worktree_version_read is 120 bytes");
_Static_assert(sizeof(worktree_opened) == 72, "worktree_opened is 72 bytes");
_Static_assert(sizeof(worktree_scope_asked) == 64, "worktree_scope_asked is 64 bytes");
_Static_assert(sizeof(worktree_scope_changed) == 56, "worktree_scope_changed is 56 bytes");
_Static_assert(sizeof(worktree_edited) == 184, "worktree_edited is 184 bytes");
_Static_assert(sizeof(worktree_row_said) == 80, "worktree_row_said is 80 bytes");
_Static_assert(sizeof(worktree_moved) == 96, "worktree_moved is 96 bytes");
_Static_assert(sizeof(worktree_edit_judged) == 80, "worktree_edit_judged is 80 bytes");
_Static_assert(sizeof(worktree_fitted) == 80, "worktree_fitted is 80 bytes");
_Static_assert(sizeof(worktree_called) == 112, "worktree_called is 112 bytes");
_Static_assert(sizeof(worktree_answered) == 88, "worktree_answered is 88 bytes");
_Static_assert(sizeof(worktree_done_said) == 32, "worktree_done_said is 32 bytes");
_Static_assert(sizeof(worktree_offered) == 72, "worktree_offered is 72 bytes");
_Static_assert(sizeof(worktree_line_seen) == 32, "worktree_line_seen is 32 bytes");
_Static_assert(sizeof(worktree_closed) == 40, "worktree_closed is 40 bytes");
_Static_assert(sizeof(worktree_quiet) == 24, "worktree_quiet is 24 bytes");
_Static_assert(sizeof(worktree_stopped) == 56, "worktree_stopped is 56 bytes");

extern const ev_entry worktree_version_read_entry;
extern const ev_entry worktree_opened_entry;
extern const ev_entry worktree_scope_asked_entry;
extern const ev_entry worktree_scope_changed_entry;
extern const ev_entry worktree_edited_entry;
extern const ev_entry worktree_row_said_entry;
extern const ev_entry worktree_moved_entry;
extern const ev_entry worktree_edit_judged_entry;
extern const ev_entry worktree_fitted_entry;
extern const ev_entry worktree_called_entry;
extern const ev_entry worktree_answered_entry;
extern const ev_entry worktree_done_said_entry;
extern const ev_entry worktree_offered_entry;
extern const ev_entry worktree_line_seen_entry;
extern const ev_entry worktree_closed_entry;
extern const ev_entry worktree_quiet_entry;
extern const ev_entry worktree_stopped_entry;
extern const ev_catalog worktree_library;

#endif
