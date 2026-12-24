#ifndef SYSTEMS_POSTING_EDITORIAL_CATALOG_EDITORIAL_POSTING_H
#define SYSTEMS_POSTING_EDITORIAL_CATALOG_EDITORIAL_POSTING_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    EDITORIAL_CALL_ASKED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 47,
    EDITORIAL_CALL_REPLY = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 48,
    EDITORIAL_DECLARE_ROW = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 49,
    EDITORIAL_IO_BLOB_PART = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 50,
    EDITORIAL_IO_BLOB_CLOSE = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 51,
    EDITORIAL_POSTING_APPROVER_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 52,
    EDITORIAL_POSTING_EDITOR_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 53,
    EDITORIAL_POSTING_AUDITED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 54,
    EDITORIAL_POSTING_ANSWERED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 55,
    EDITORIAL_POSTING_EDIT_BLOB = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 56,
    EDITORIAL_SETUP_AUDITED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 57,
    EDITORIAL_SETUP_SHOW_WANTED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 58,
    EDITORIAL_IO_BLOB_STORED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 59,
    EDITORIAL_DESK_CLEARED = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 60
};

enum {
    EDITORIAL_SETUP_TOOL_FIRST = 9, EDITORIAL_SETUP_TOOLS = 10, EDITORIAL_SETUP_TOOL_LAST = 18,
    EDITORIAL_SETUP_AUDITED_BYTES = 56, EDITORIAL_SETUP_SHOW_WANTED_BYTES = 40, EDITORIAL_SETUP_SETTING_MAX = 31,
    EDITORIAL_SETUP_OUTCOME_ALLOWED = 1, EDITORIAL_SETUP_OUTCOME_REFUSED = 2,
    EDITORIAL_SETUP_OUTCOME_NOT_FOUND = 3, EDITORIAL_SETUP_OUTCOME_INVALID = 4,
    EDITORIAL_SETUP_SECTION_ALL = 0, EDITORIAL_SETUP_SECTION_CHANNELS = 1, EDITORIAL_SETUP_SECTION_ROUTES = 2,
    EDITORIAL_SETUP_SECTION_RULES = 3, EDITORIAL_SETUP_SECTION_LIMITS = 4,
    EDITORIAL_SETUP_SECTION_ACCESS = 5, EDITORIAL_SETUP_SECTION_MAX = 5
};

enum {
    POSTING_TOOL_WAITING = 0, POSTING_TOOL_SHOW = 1, POSTING_TOOL_EDIT = 2,
    POSTING_TOOL_APPROVE = 3, POSTING_TOOL_APPROVE_PERIOD = 4, POSTING_TOOL_REJECT = 5,
    POSTING_TOOL_WITHDRAW = 6, POSTING_TOOL_SCHEDULE = 7, POSTING_TOOL_WHERE = 8,
    POSTING_TOOL_ALERTS = 19, POSTING_TOOL_WAITING_ALL = 20, POSTING_TOOL_CLEAR = 21, POSTING_TOOL_UNKNOWN = 22,
    POSTING_TOOL_RESOLVE = 23, POSTING_TOOL_LAST = 23,
    POSTING_TOOLS = 9, POSTING_FAMILIES = 1,
    POSTING_ACTIONS = 9, POSTING_APPROVE_PERIOD_MAX = 64
};

enum { POSTING_ROLE_NONE = 0, POSTING_ROLE_READER = 1, POSTING_ROLE_EDITOR = 2 };
enum { POSTING_AUDIT_ALLOWED = 1, POSTING_AUDIT_REFUSED = 2, POSTING_AUDIT_NOT_FOUND = 3, POSTING_AUDIT_INVALID = 4 };
enum { POSTING_OUTCOME_OK = 1, POSTING_OUTCOME_REFUSED = 2, POSTING_OUTCOME_NOT_FOUND = 3,
       POSTING_OUTCOME_INVALID = 4, POSTING_OUTCOME_BROKEN = 5 };

enum {
    POSTING_REASON_OK = 0, POSTING_REASON_POSTS_FULL = 1, POSTING_REASON_BAD_CHANNEL = 2,
    POSTING_REASON_TOO_LONG = 3, POSTING_REASON_TOO_MANY_IMAGES = 4, POSTING_REASON_CUT_FIELD = 5,
    POSTING_REASON_BAD_TRANSITION = 6, POSTING_REASON_BAD_RULE = 7, POSTING_REASON_PUB_BASE = 8,
    POSTING_REASON_CALLER_CLASS = 30, POSTING_REASON_ROLE_DENIED = 31, POSTING_REASON_NOT_APPROVER = 32,
    POSTING_REASON_UNKNOWN_TOOL = 33, POSTING_REASON_UNAVAILABLE = 34, POSTING_REASON_BAD_ARGS = 35,
    POSTING_REASON_POST_NOT_FOUND = 36, POSTING_REASON_EVENT_NOT_FOUND = 37, POSTING_REASON_STALE_HASH = 38,
    POSTING_REASON_NO_TEXT = 39, POSTING_REASON_BAD_BLOB = 40, POSTING_REASON_BLOB_MISSING = 41,
    POSTING_REASON_BLOB_MISMATCH = 42, POSTING_REASON_BAD_PERIOD = 43, POSTING_REASON_TOO_MANY_PAIRS = 44,
    POSTING_REASON_RESTRICTED_TERM = 45, POSTING_REASON_FORBIDDEN_PRICE = 46, POSTING_REASON_INVALID_UTF8 = 47,
    POSTING_REASON_BLIND_APPROVAL = 48, POSTING_REASON_OUT_OF_PERIOD = 49,
    POSTING_REASON_DESK_UNTYPEABLE = 50, POSTING_REASON_DESK_TOO_LONG = 51,
    POSTING_REASON_TIME_REFUSED = 52, POSTING_REASON_TOO_FEW_PICTURES = 53,
    POSTING_REASON_APPROVAL_REFUSED = 54, POSTING_REASON_DRAFT_BEHIND = 55, POSTING_REASON_UNCLEAR = 56,
    POSTING_REASON_PLACE_CHANGED = 57, POSTING_REASON_RULE_CHANGED = 58,
    POSTING_REASON_DAY_CHANGED = 59, POSTING_REASON_NO_TIME_LATER = 60,
    POSTING_REASON_SOONER = 61, POSTING_REASON_UNSEEN_SIGN = 62, POSTING_REASON_END,
    POSTING_REASON_MAX = 63, POSTING_REASON_READ_MAX = 127
};

enum {
    EDITORIAL_POSTING_APPROVER_BYTES = 8, EDITORIAL_POSTING_EDITOR_BYTES = 8,
    EDITORIAL_POSTING_AUDITED_BYTES = 32, EDITORIAL_POSTING_ANSWERED_BYTES = 96,
    EDITORIAL_POSTING_TAIL_MAX = 4096, EDITORIAL_POSTING_EDIT_BLOB_BYTES = 216,
    EDITORIAL_DESK_CLEARED_BYTES = 8
};

typedef struct editorial_posting_approver_set { uint32_t person; uint8_t enabled; uint8_t reserved[3]; } editorial_posting_approver_set;
typedef struct editorial_posting_editor_set { uint32_t person; uint8_t role; uint8_t reserved[3]; } editorial_posting_editor_set;

typedef struct editorial_posting_audited {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint64_t call_conn;
    uint32_t person;
    uint8_t action;
    uint8_t caller;
    uint8_t outcome;
    uint8_t reason;
} editorial_posting_audited;

typedef struct editorial_posting_answered {
    call_request call;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    int64_t period_from_utc;
    int64_t period_to_utc;
    uint32_t revision;
    uint16_t count;
    uint16_t refused_count;
    uint16_t tail_bytes;
    uint8_t action;
    uint8_t outcome;
    uint8_t reason;
    uint8_t has_blob;
    uint8_t reserved[2];
} editorial_posting_answered;

typedef struct editorial_posting_edit_blob {
    call_request call;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t blob_hash[EDITORIAL_HASH_BYTES];
    uint32_t revision;
    uint16_t text_bytes;
    uint8_t image_count;
    uint8_t has_images;
    char images[EDITORIAL_IMAGES_BYTES];
} editorial_posting_edit_blob;

typedef struct editorial_desk_cleared {
    uint32_t person;
    uint16_t site_id;
    uint8_t reason;
    uint8_t reserved;
} editorial_desk_cleared;

typedef struct editorial_setup_audited {
    uint8_t value_hash[EDITORIAL_HASH_BYTES]; uint64_t call_conn; uint32_t person; uint16_t action;
    uint8_t caller; uint8_t setting_kind; uint8_t outcome; uint8_t reason; uint8_t reserved[6];
} editorial_setup_audited;
typedef struct editorial_setup_show_wanted { call_request call; uint8_t section; uint8_t reserved[7]; } editorial_setup_show_wanted;

_Static_assert(sizeof(editorial_posting_approver_set) == EDITORIAL_POSTING_APPROVER_BYTES, "approver_set is 8 B");
_Static_assert(sizeof(editorial_posting_editor_set) == EDITORIAL_POSTING_EDITOR_BYTES, "editor_set is 8 B");
_Static_assert(sizeof(editorial_posting_audited) == EDITORIAL_POSTING_AUDITED_BYTES, "audited is 32 B");
_Static_assert(sizeof(editorial_posting_answered) == EDITORIAL_POSTING_ANSWERED_BYTES, "answered is 96 B");
_Static_assert(sizeof(editorial_posting_edit_blob) == EDITORIAL_POSTING_EDIT_BLOB_BYTES, "edit_blob is 216 B");
_Static_assert(sizeof(editorial_desk_cleared) == EDITORIAL_DESK_CLEARED_BYTES, "desk_cleared is 8 B");
_Static_assert(offsetof(editorial_desk_cleared, site_id) == 4, "desk_cleared.site_id at 4");
_Static_assert(offsetof(editorial_desk_cleared, reason) == 6, "desk_cleared.reason at 6");
_Static_assert(sizeof(editorial_setup_audited) == EDITORIAL_SETUP_AUDITED_BYTES, "setup_audited is 56 B");
_Static_assert(sizeof(editorial_setup_show_wanted) == EDITORIAL_SETUP_SHOW_WANTED_BYTES, "setup_show_wanted is 40 B");

extern const ev_entry editorial_posting_approver_set_entry;
extern const ev_entry editorial_posting_editor_set_entry;
extern const ev_entry editorial_posting_audited_entry;
extern const ev_entry editorial_posting_answered_entry;
extern const ev_entry editorial_posting_edit_blob_entry;
extern const ev_entry editorial_desk_cleared_entry;
extern const ev_entry editorial_setup_audited_entry;
extern const ev_entry editorial_setup_show_wanted_entry;

#endif
