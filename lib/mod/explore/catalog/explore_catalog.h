#ifndef LIB_MOD_EXPLORE_CATALOG_EXPLORE_CATALOG_H
#define LIB_MOD_EXPLORE_CATALOG_EXPLORE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    EXPLORE_TARGET_BYTES = 128,
    EXPLORE_TALLY_BYTES = 72,
    EXPLORE_JUDGED_BYTES = 24,
    EXPLORE_JUDGED_ROW_BYTES = 16,
    EXPLORE_FOUND_BYTES = 192,
    EXPLORE_CHECKED_BYTES = 72,
    EXPLORE_CASE_OPENED_BYTES = 144,
    EXPLORE_CASE_SEEN_BYTES = 40,
    EXPLORE_CASE_CLOSED_BYTES = 88,
    EXPLORE_RULE_CHANGED_BYTES = 48,
    EXPLORE_PAUSED_BYTES = 40,
    EXPLORE_LIMIT_SET_BYTES = 24,
    EXPLORE_VERSION_TOLD_BYTES = 96,
    EXPLORE_FOUND_AGAIN_BYTES = 32,
    EXPLORE_RULE_NAMED_BYTES = 32,
    EXPLORE_RULE_SAID_BYTES = 80,
    EXPLORE_SWITCHED_BYTES = 24,
    EXPLORE_REFUSED_BYTES = 40,
    EXPLORE_RESTED_BYTES = 32
};

enum { EXPLORE_ENTRIES = 18, EXPLORE_DIGEST_BYTES = 32, EXPLORE_LIST_MOST = 65536 };

enum { EXPLORE_NAME_MOST = 128, EXPLORE_RULE_MOST = 64, EXPLORE_SENTENCE_MOST = 1024, EXPLORE_RULE_NUMBER_MOST = 999 };

enum { EXPLORE_JUDGED_MOST = 256, EXPLORE_RUNS_ROOM = 16, EXPLORE_WHY_ROOM = 16, EXPLORE_SEEN_LEAST = 10 };

enum { EXPLORE_KIND_EXPLORER = 1, EXPLORE_KIND_RANDOM_INPUT = 2, EXPLORE_KIND_ROOM = 32 };

enum { EXPLORE_RANK_NEW = 1, EXPLORE_RANK_RELEASE = 2, EXPLORE_RANK_LIVE = 3, EXPLORE_RANK_REST = 4 };

enum {
    EXPLORE_TARGET_FIRST_SEEN = 1,
    EXPLORE_TARGET_OTHER_APP = 2,
    EXPLORE_TARGET_OTHER_SCREENS = 3,
    EXPLORE_TARGET_OTHER_RANK = 4,
    EXPLORE_TARGET_LIVE = 5,
    EXPLORE_TARGET_GONE = 6,
    EXPLORE_TARGET_PLACE_NEEDED = 7,
    EXPLORE_TARGET_OTHER_WEIGHT = 8
};

enum { EXPLORE_RULE_LOOKED = 1, EXPLORE_RULE_NEVER_LOOKED = 2, EXPLORE_RULE_NOT_CHECKED = 3, EXPLORE_RULE_NOT_COUNTED = 4 };

enum {
    EXPLORE_FAMILY_PLATFORM = 1,
    EXPLORE_FAMILY_NEVER_ALLOWED = 2,
    EXPLORE_FAMILY_COMPARISON = 3,
    EXPLORE_FAMILY_APP = 4,
    EXPLORE_FAMILY_ROOM = 16
};

enum {
    EXPLORE_WAY_USED = 1,
    EXPLORE_WAY_PHONE_AND_DESKTOP = 2,
    EXPLORE_WAY_TEXT_SIZES = 3,
    EXPLORE_WAY_OLD_AND_NEW = 4,
    EXPLORE_WAY_PICTURES = 5,
    EXPLORE_WAY_OUT = 6,
    EXPLORE_WAY_RANDOM_INPUT = 7,
    EXPLORE_WAY_ROOM = 32
};

enum { EXPLORE_END_ALL_RUNS = 1, EXPLORE_END_NO_PROGRAM = 2, EXPLORE_END_NO_FOLDER = 3, EXPLORE_END_FAILED = 4 };

enum { EXPLORE_ABOUT_PRODUCT = 1, EXPLORE_ABOUT_SIMULATION = 2 };

enum {
    EXPLORE_HOW_REPAIRED = 1,
    EXPLORE_HOW_NO_FAULT = 2,
    EXPLORE_HOW_RULE_WRONG = 3,
    EXPLORE_HOW_RIGHT = 4,
    EXPLORE_HOW_NOT_REPAIRED = 5,
    EXPLORE_HOW_ROOM = 16
};

enum { EXPLORE_QUIET_UNTIL_NEWER = 0, EXPLORE_QUIET_UNTIL_NEWER_APP = 1, EXPLORE_QUIET_UNTIL_A_PERSON = 2 };

enum { EXPLORE_STATE_TRIAL = 1, EXPLORE_STATE_WAITS = 2, EXPLORE_STATE_LIVE = 3, EXPLORE_STATE_OFF = 4 };

enum { EXPLORE_CHANGE_ENOUGH = 1, EXPLORE_CHANGE_FOUND = 2, EXPLORE_CHANGE_PERSON = 3 };

enum { EXPLORE_PAUSE_LIMIT = 1, EXPLORE_PAUSE_SIMULATION = 2, EXPLORE_PAUSE_PERSON = 3 };

enum { EXPLORE_CALLER_PERSON = 1, EXPLORE_CALLER_PROGRAM = 2 };

enum {
    EXPLORE_TOLD_CHANGED = 1,
    EXPLORE_TOLD_RELEASE = 2,
    EXPLORE_TOLD_LIVE = 3,
    EXPLORE_TOLD_GONE = 4,
    EXPLORE_TOLD_NOT_LIVE = 5,
    EXPLORE_TOLD_SCREENS = 6
};

enum { EXPLORE_SCREEN_NOT_KNOWN = 0, EXPLORE_SCREEN_NO = 1, EXPLORE_SCREEN_YES = 2 };

enum { EXPLORE_SOURCE_NONE = 0, EXPLORE_SOURCE_LANDING = 1, EXPLORE_SOURCE_RELEASE = 2, EXPLORE_SOURCE_ROOM = 16 };

enum { EXPLORE_SAY_LIVE = 1, EXPLORE_SAY_OFF = 2, EXPLORE_SAY_TRIAL = 3, EXPLORE_SAY_RIGHT = 4 };

enum {
    EXPLORE_REFUSED_LIST_FULL = 1,
    EXPLORE_REFUSED_CAUSES_FULL = 2,
    EXPLORE_REFUSED_CASES_FULL = 3,
    EXPLORE_REFUSED_RULES_FULL = 4,
    EXPLORE_REFUSED_VERSIONS_FULL = 5,
    EXPLORE_REFUSED_VERSION_NOT_KNOWN = 6,
    EXPLORE_REFUSED_FIND_NOT_KNOWN = 7,
    EXPLORE_REFUSED_FIND_NOT_LISTED = 8,
    EXPLORE_REFUSED_CASE_NOT_OPEN = 9,
    EXPLORE_REFUSED_RULE_NOT_KNOWN = 10,
    EXPLORE_REFUSED_IS_SO_ALREADY = 11,
    EXPLORE_REFUSED_CONTRADICTS = 12,
    EXPLORE_REFUSED_NEEDS_FOLDER = 13,
    EXPLORE_REFUSED_ONLY_A_PERSON = 14,
    EXPLORE_REFUSED_ALL_OFF = 15,
    EXPLORE_REFUSED_ROOM = 32
};

enum { EXPLORE_REST_FAILED = 1, EXPLORE_REST_NOT_READ = 2, EXPLORE_REST_NO_PROGRAM = 3 };

typedef struct explore_item_key {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} explore_item_key;

typedef struct explore_target {
    uint64_t version;
    uint64_t good_version;
    uint64_t told;
    uint64_t app_first;
    uint64_t screens_first;
    uint8_t app_digest[EXPLORE_DIGEST_BYTES];
    uint8_t screens_digest[EXPLORE_DIGEST_BYTES];
    uint32_t target;
    uint32_t project;
    uint32_t weight;
    uint16_t name_bytes;
    uint8_t rank;
    uint8_t kind;
    uint8_t is_on;
    uint8_t live;
    uint8_t why;
    uint8_t aim;
    uint32_t spare;
} explore_target;

typedef struct explore_tally {
    uint64_t version;
    uint64_t steps;
    uint64_t processor_ms;
    uint32_t target;
    uint32_t hour;
    uint32_t pieces;
    uint32_t rechecks;
    uint32_t dropped;
    uint32_t failed;
    uint32_t fresh;
    uint32_t finds;
    uint32_t screens_seen;
    uint32_t screens_all;
    uint16_t node;
    uint8_t list_full;
    uint8_t spare;
    uint32_t dull_pieces;
} explore_tally;

typedef struct explore_judged {
    uint64_t version;
    uint32_t target;
    uint32_t hour;
    uint16_t count;
    uint16_t node;
    uint32_t spare;
} explore_judged;

typedef struct explore_judged_row {
    uint64_t rule_part;
    uint32_t times;
    uint16_t rule_number;
    uint8_t rule_family;
    uint8_t state;
} explore_judged_row;

typedef struct explore_found {
    uint64_t version;
    uint64_t seed;
    uint64_t cause;
    uint64_t rule_part;
    uint64_t spent_ms;
    uint8_t app_digest[EXPLORE_DIGEST_BYTES];
    uint8_t screens_digest[EXPLORE_DIGEST_BYTES];
    uint8_t old_digest[EXPLORE_DIGEST_BYTES];
    uint8_t list_digest[EXPLORE_DIGEST_BYTES];
    uint32_t list_bytes;
    uint32_t steps;
    uint32_t generator;
    uint32_t target;
    uint16_t node;
    uint16_t rule_number;
    uint16_t rule_bytes;
    uint8_t rule_family;
    uint8_t way;
} explore_found;

typedef struct explore_checked {
    uint64_t find;
    uint64_t cause;
    uint64_t processor_ms;
    uint8_t list_digest[EXPLORE_DIGEST_BYTES];
    uint32_t list_bytes;
    uint32_t steps;
    uint16_t node;
    uint8_t runs;
    uint8_t came_back;
    uint8_t end;
    uint8_t finished;
    uint8_t spare[2];
} explore_checked;

typedef struct explore_case_opened {
    uint64_t find;
    uint64_t checked;
    uint64_t cause;
    uint64_t version;
    uint64_t good_version;
    uint64_t before;
    int64_t found_us;
    uint64_t rule_part;
    uint8_t list_digest[EXPLORE_DIGEST_BYTES];
    uint32_t list_bytes;
    uint32_t steps_before;
    uint32_t steps;
    uint32_t target;
    uint32_t project;
    uint32_t place;
    uint32_t limit;
    uint32_t users;
    uint16_t rule_number;
    uint16_t name_bytes;
    uint16_t rule_bytes;
    uint8_t rule_family;
    uint8_t way;
    uint8_t about;
    uint8_t runs;
    uint8_t came_back;
    uint8_t finished;
    uint32_t spare;
} explore_case_opened;

typedef struct explore_case_seen {
    uint64_t case_number;
    uint64_t version;
    uint64_t cause;
    uint32_t target;
    uint32_t project;
    uint32_t times;
    uint32_t spare;
} explore_case_seen;

typedef struct explore_case_closed {
    uint64_t case_number;
    uint64_t version;
    uint64_t cause;
    uint64_t app_first;
    uint64_t screens_first;
    uint64_t good_version;
    explore_item_key item;
    uint64_t said;
    uint32_t target;
    uint32_t project;
    uint32_t person;
    uint8_t how;
    uint8_t quiet;
    uint16_t spare;
} explore_case_closed;

typedef struct explore_rule_changed {
    uint64_t rule_part;
    uint64_t counted;
    uint64_t said;
    uint64_t find;
    uint32_t target;
    uint32_t person;
    uint16_t rule_number;
    uint8_t rule_family;
    uint8_t state;
    uint8_t state_before;
    uint8_t why;
    uint8_t spare[2];
} explore_rule_changed;

typedef struct explore_paused {
    uint64_t case_number;
    uint64_t said;
    uint32_t target;
    uint32_t person;
    uint32_t cases;
    uint32_t limit;
    uint8_t is_on;
    uint8_t why;
    uint8_t spare[6];
} explore_paused;

typedef struct explore_limit_set {
    uint64_t answer_to;
    uint32_t limit;
    uint32_t person;
    uint8_t caller;
    uint8_t spare[7];
} explore_limit_set;

typedef struct explore_version_told {
    uint64_t source;
    uint64_t good_version;
    uint8_t app_digest[EXPLORE_DIGEST_BYTES];
    uint8_t screens_digest[EXPLORE_DIGEST_BYTES];
    uint32_t project;
    uint16_t name_bytes;
    uint8_t kind;
    uint8_t what;
    uint8_t has_screen;
    uint8_t source_system;
    uint8_t spare[6];
} explore_version_told;

typedef struct explore_found_again {
    uint64_t version;
    uint64_t cause;
    uint32_t target;
    uint32_t hour;
    uint32_t times;
    uint16_t node;
    uint16_t spare;
} explore_found_again;

typedef struct explore_rule_named {
    uint64_t rule_part;
    uint64_t version;
    uint32_t target;
    uint16_t rule_number;
    uint16_t rule_bytes;
    uint16_t sentence_bytes;
    uint8_t rule_family;
    uint8_t ended;
    uint8_t cut;
    uint8_t spare[3];
} explore_rule_named;

typedef struct explore_rule_said {
    uint64_t rule_part;
    uint64_t case_number;
    uint64_t answer_to;
    uint64_t reason_bytes;
    uint8_t reason_digest[EXPLORE_DIGEST_BYTES];
    uint32_t target;
    uint32_t person;
    uint16_t rule_number;
    uint8_t rule_family;
    uint8_t say;
    uint8_t caller;
    uint8_t reason_seal;
    uint8_t spare[2];
} explore_rule_said;

typedef struct explore_switched {
    uint64_t answer_to;
    uint32_t target;
    uint32_t person;
    uint8_t is_on;
    uint8_t caller;
    uint8_t spare[6];
} explore_switched;

typedef struct explore_refused {
    uint64_t about;
    uint64_t cause;
    uint64_t answer_to;
    uint32_t target;
    uint32_t person;
    uint8_t what;
    uint8_t reason;
    uint8_t spare[6];
} explore_refused;

typedef struct explore_rested {
    uint64_t version;
    int64_t until_us;
    uint32_t target;
    int32_t code;
    uint16_t node;
    uint16_t failed;
    uint8_t why;
    uint8_t spare[3];
} explore_rested;

_Static_assert(sizeof(explore_target) == EXPLORE_TARGET_BYTES, "explore.target is 128 bytes");
_Static_assert(sizeof(explore_tally) == EXPLORE_TALLY_BYTES, "explore.tally is 72 bytes");
_Static_assert(sizeof(explore_judged) == EXPLORE_JUDGED_BYTES, "explore.judged is 24 bytes");
_Static_assert(sizeof(explore_judged_row) == EXPLORE_JUDGED_ROW_BYTES, "a row of explore.judged is 16 bytes");
_Static_assert(sizeof(explore_found) == EXPLORE_FOUND_BYTES, "explore.found is 192 bytes");
_Static_assert(sizeof(explore_checked) == EXPLORE_CHECKED_BYTES, "explore.checked is 72 bytes");
_Static_assert(sizeof(explore_case_opened) == EXPLORE_CASE_OPENED_BYTES, "explore.case_opened is 144 bytes");
_Static_assert(sizeof(explore_case_seen) == EXPLORE_CASE_SEEN_BYTES, "explore.case_seen is 40 bytes");
_Static_assert(sizeof(explore_case_closed) == EXPLORE_CASE_CLOSED_BYTES, "explore.case_closed is 88 bytes");
_Static_assert(sizeof(explore_rule_changed) == EXPLORE_RULE_CHANGED_BYTES, "explore.rule_changed is 48 bytes");
_Static_assert(sizeof(explore_paused) == EXPLORE_PAUSED_BYTES, "explore.paused is 40 bytes");
_Static_assert(sizeof(explore_limit_set) == EXPLORE_LIMIT_SET_BYTES, "explore.limit_set is 24 bytes");
_Static_assert(sizeof(explore_version_told) == EXPLORE_VERSION_TOLD_BYTES, "explore.version_told is 96 bytes");
_Static_assert(sizeof(explore_found_again) == EXPLORE_FOUND_AGAIN_BYTES, "explore.found_again is 32 bytes");
_Static_assert(sizeof(explore_rule_named) == EXPLORE_RULE_NAMED_BYTES, "explore.rule_named is 32 bytes");
_Static_assert(sizeof(explore_rule_said) == EXPLORE_RULE_SAID_BYTES, "explore.rule_said is 80 bytes");
_Static_assert(sizeof(explore_switched) == EXPLORE_SWITCHED_BYTES, "explore.switched is 24 bytes");
_Static_assert(sizeof(explore_refused) == EXPLORE_REFUSED_BYTES, "explore.refused is 40 bytes");
_Static_assert(sizeof(explore_rested) == EXPLORE_RESTED_BYTES, "explore.rested is 32 bytes");

extern const ev_entry explore_target_entry;
extern const ev_entry explore_tally_entry;
extern const ev_entry explore_judged_entry;
extern const ev_entry explore_found_entry;
extern const ev_entry explore_checked_entry;
extern const ev_entry explore_case_opened_entry;
extern const ev_entry explore_case_seen_entry;
extern const ev_entry explore_case_closed_entry;
extern const ev_entry explore_rule_changed_entry;
extern const ev_entry explore_paused_entry;
extern const ev_entry explore_limit_set_entry;
extern const ev_entry explore_version_told_entry;
extern const ev_entry explore_found_again_entry;
extern const ev_entry explore_rule_named_entry;
extern const ev_entry explore_rule_said_entry;
extern const ev_entry explore_switched_entry;
extern const ev_entry explore_refused_entry;
extern const ev_entry explore_rested_entry;
extern const ev_catalog explore_library;

#endif
