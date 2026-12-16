#ifndef SYSTEMS_HOUSE_CASES_CATALOG_CASES_CATALOG_H
#define SYSTEMS_HOUSE_CASES_CATALOG_CASES_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/upload/catalog/upload_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    CASES_SCOPE = 2,
    CASES_CASE_SET = CASES_SCOPE * EV_SCOPE_KINDS + 0,
    CASES_RELATED = CASES_SCOPE * EV_SCOPE_KINDS + 1,
    CASES_PERSON_SET = CASES_SCOPE * EV_SCOPE_KINDS + 2,
    CASES_PERSON_ROLE = CASES_SCOPE * EV_SCOPE_KINDS + 3,
    CASES_ENTRY_ADDED = CASES_SCOPE * EV_SCOPE_KINDS + 4,
    CASES_ACTION_SET = CASES_SCOPE * EV_SCOPE_KINDS + 5,
    CASES_ACTION_DONE = CASES_SCOPE * EV_SCOPE_KINDS + 6,
    CASES_OUTCOME_SET = CASES_SCOPE * EV_SCOPE_KINDS + 7,
    CASES_ACCESS_SET = CASES_SCOPE * EV_SCOPE_KINDS + 8,
    CASES_VIEWED = CASES_SCOPE * EV_SCOPE_KINDS + 9,
    CASES_ERASED = CASES_SCOPE * EV_SCOPE_KINDS + 10,
    CASES_EXPORTED = CASES_SCOPE * EV_SCOPE_KINDS + 11,
    CASES_CLOCK_TICK = CASES_SCOPE * EV_SCOPE_KINDS + 12,
    CASES_CALL_ASKED = CASES_SCOPE * EV_SCOPE_KINDS + 13,
    CASES_CALL_REPLY = CASES_SCOPE * EV_SCOPE_KINDS + 14,
    CASES_DECLARE_ROW = CASES_SCOPE * EV_SCOPE_KINDS + 15,
    CASES_CLOCK_WAKE = CASES_SCOPE * EV_SCOPE_KINDS + 16,
    CASES_MEDIA_SET = CASES_SCOPE * EV_SCOPE_KINDS + 17,
    CASES_MEDIA_SEEN = CASES_SCOPE * EV_SCOPE_KINDS + 18,
    CASES_UPLOAD_OPENED = CASES_SCOPE * EV_SCOPE_KINDS + 19,
    CASES_RIGHTS_CHANGED = CASES_SCOPE * EV_SCOPE_KINDS + 20,
    CASES_UPLOAD_ASKED = CASES_SCOPE * EV_SCOPE_KINDS + 21,
    CASES_UPLOAD_FINISHED = CASES_SCOPE * EV_SCOPE_KINDS + 22,
    CASES_UPLOAD_ANSWER = CASES_SCOPE * EV_SCOPE_KINDS + 23,
    CASES_UPLOAD_SERVE = CASES_SCOPE * EV_SCOPE_KINDS + 24,
    CASES_UPLOAD_SENT = CASES_SCOPE * EV_SCOPE_KINDS + 25,
    CASES_UPLOAD_REVOKED = CASES_SCOPE * EV_SCOPE_KINDS + 26,
    CASES_UPLOAD_SWEEP = CASES_SCOPE * EV_SCOPE_KINDS + 27,
    CASES_ARTICLE_UPLOAD = CASES_SCOPE * EV_SCOPE_KINDS + 28,
    CASES_MEDIA_REMOVED = CASES_SCOPE * EV_SCOPE_KINDS + 29,
    CASES_UPLOAD_ARTICLE_ASKED = CASES_SCOPE * EV_SCOPE_KINDS + 30
};

enum { CASES_ENTRY_COUNT = 31, CASES_OWN_COUNT = 18, CASES_LIBRARY_COUNT = 4, CASES_TOOLS = 19 };

enum {
    CASES_TOOL_OPEN = 0,
    CASES_TOOL_GET = 1,
    CASES_TOOL_LIST = 2,
    CASES_TOOL_GRANT = 3,
    CASES_TOOL_REVOKE = 4,
    CASES_TOOL_STATUS = 5,
    CASES_TOOL_SET_PERSON = 6,
    CASES_TOOL_PERSON = 7,
    CASES_TOOL_PEOPLE = 8,
    CASES_TOOL_ROLE = 9,
    CASES_TOOL_RELATE = 10,
    CASES_TOOL_ENTRY = 11,
    CASES_TOOL_ENTRIES = 12,
    CASES_TOOL_ACTION = 13,
    CASES_TOOL_DONE = 14,
    CASES_TOOL_OUTCOME = 15,
    CASES_TOOL_BANS = 16,
    CASES_TOOL_AUDIT = 17,
    CASES_TOOL_ERASE = 18
};

enum {
    CASES_TITLE_MIN = 1,
    CASES_TITLE_MAX = 160,
    CASES_DESCRIPTION_MAX = 16000,
    CASES_CASE_TEXT_MAX = 16160,
    CASES_ALIAS_MAX = 64,
    CASES_PROFILE_DESCRIPTION_MAX = 3000,
    CASES_CONTACTS_MAX = 1000,
    CASES_PROFILE_TEXT_MAX = 4064,
    CASES_ENTRY_TEXT_MAX = 32000,
    CASES_WHAT_MAX = 500,
    CASES_RESULT_MAX = 2000,
    CASES_AUTHORITY_MAX = 160,
    CASES_REFERENCE_MAX = 160,
    CASES_OUTCOME_TEXT_MAX = 320,
    CASES_REASON_TEXT_MAX = 512,
    CASES_EXPORT_MAX = 16777216
};

enum {
    CASES_NUMBER_MIN = 2000001,
    CASES_NUMBER_MAX = 2099999,
    CASES_DAY_MIN = 10957,
    CASES_DAY_MAX = 47481,
    CASES_EVENT_BYTES = 16,
    CASES_PHOTOS = 4,
    CASES_ENTRY_MEDIA = 8,
    CASES_SERIES = 4,
    CASES_SERIES_BYTES = 64,
    CASES_HASH_BYTES = 32,
    CASES_MEDIA_PARTS = 64,
    CASES_MEDIA_HASHES = 2048
};

enum { CASES_STATUS_OPEN = 1, CASES_STATUS_INVESTIGATING = 2, CASES_STATUS_DECIDED = 3, CASES_STATUS_CLOSED = 4 };

enum { CASES_PLACE_INSIDE = 1, CASES_PLACE_OUTSIDE = 2 };

enum { CASES_REASON_LEGAL_EVIDENCE = 1, CASES_REASON_STATED = 2 };

enum { CASES_ROLE_NONE = 0, CASES_ROLE_SUBJECT = 1, CASES_ROLE_VICTIM = 2, CASES_ROLE_WITNESS = 3, CASES_ROLE_REPORTER = 4,
       CASES_ROLE_STAFF = 5 };

enum { CASES_SOURCE_STAFF = 1, CASES_SOURCE_GUEST = 2, CASES_SOURCE_CAMERA = 3, CASES_SOURCE_AUTHORITY = 4, CASES_SOURCE_OTHER = 5 };

enum { CASES_OUTCOME_WITHDRAWN = 0, CASES_OUTCOME_TALKED = 1, CASES_OUTCOME_WARNED = 2, CASES_OUTCOME_BANNED = 3,
       CASES_OUTCOME_REPORTED = 4 };

enum { CASES_BAN_NONE = 0, CASES_BAN_ALL = 1, CASES_BAN_SERIES = 2 };

enum { CASES_LEVEL_REVOKED = 0, CASES_LEVEL_VIEW = 1, CASES_LEVEL_CONTRIBUTE = 2 };

enum { CASES_SEEN_ALLOWED = 1, CASES_SEEN_REFUSED = 2, CASES_SEEN_NOT_FOUND = 3, CASES_SEEN_INVALID = 4 };

enum { CASES_ACTION_FIRST = 1, CASES_ACTION_LAST = 20 };

enum { CASES_TARGET_CASE = 1, CASES_TARGET_PROFILE = 2 };

enum { CASES_OWNER_CASE = 1, CASES_OWNER_ARTICLE = 2 };

enum { CASES_SCOPE_STAFF = 1, CASES_SCOPE_OWNERS = 2, CASES_SCOPE_CASE = 3 };

enum { CASES_UPLOAD_IMAGE = 1, CASES_UPLOAD_VIDEO = 2 };

enum { CASES_TYPE_JPEG = 1, CASES_TYPE_PNG = 2, CASES_TYPE_WEBP = 3, CASES_TYPE_MP4 = 4, CASES_TYPE_WEBM = 5, CASES_TYPE_QUICKTIME = 7 };

enum { CASES_MEDIA_OPEN = 1, CASES_MEDIA_DONE = 2, CASES_MEDIA_STORE = 3, CASES_MEDIA_GET = 4, CASES_MEDIA_EXPORT = 5, CASES_MEDIA_ORIGINAL = 6 };

enum {
    CASES_WHY_ALLOWED = 1,
    CASES_WHY_NO_FILE = 2,
    CASES_WHY_NO_ACCESS = 3,
    CASES_WHY_ERASED = 4,
    CASES_WHY_NO_PERSON = 5,
    CASES_WHY_TWO_PEOPLE = 6,
    CASES_WHY_FULL = 7,
    CASES_WHY_INVALID = 8,
    CASES_WHY_FAILED = 9
};

typedef struct cases_case_set {
    uint32_t case_id;
    uint32_t number;
    uint32_t editor;
    uint32_t assignee;
    int32_t night;
    uint8_t status;
    uint8_t place;
    uint8_t reason;
    uint8_t reserved[5];
    uint8_t event[CASES_EVENT_BYTES];
    uint16_t title_bytes;
    uint16_t description_bytes;
} cases_case_set;

typedef struct cases_related {
    uint32_t case_id;
    uint32_t other;
    uint32_t editor;
    uint8_t related;
    uint8_t reserved[3];
} cases_related;

typedef struct cases_person_set {
    uint32_t profile;
    uint32_t editor;
    uint32_t photos[CASES_PHOTOS];
    uint16_t alias_bytes;
    uint16_t description_bytes;
    uint16_t contacts_bytes;
    uint8_t photo_count;
    uint8_t reserved;
} cases_person_set;

typedef struct cases_person_role {
    uint32_t case_id;
    uint32_t profile;
    uint32_t editor;
    uint8_t role;
    uint8_t reserved[3];
} cases_person_role;

typedef struct cases_entry_added {
    int64_t at_us;
    uint32_t case_id;
    uint32_t entry;
    uint32_t recorder;
    uint32_t media[CASES_ENTRY_MEDIA];
    uint16_t text_bytes;
    uint8_t source;
    uint8_t media_count;
} cases_entry_added;

typedef struct cases_action_set {
    uint32_t case_id;
    uint32_t action;
    uint32_t editor;
    uint32_t assignee;
    int32_t due;
    uint16_t what_bytes;
    uint16_t reserved;
} cases_action_set;

typedef struct cases_action_done {
    uint32_t case_id;
    uint32_t action;
    uint32_t editor;
    uint16_t result_bytes;
    uint8_t done;
    uint8_t reserved;
} cases_action_done;

typedef struct cases_outcome_set {
    uint32_t case_id;
    uint32_t profile;
    uint32_t editor;
    uint32_t photo;
    int32_t ban_from;
    int32_t ban_to;
    int32_t day;
    uint16_t authority_bytes;
    uint16_t reference_bytes;
    uint8_t outcome;
    uint8_t ban_scope;
    uint8_t series_count;
    uint8_t reserved[5];
    uint8_t series[CASES_SERIES_BYTES];
} cases_outcome_set;

typedef struct cases_access_set {
    uint32_t case_id;
    uint32_t person;
    uint32_t editor;
    int32_t end_day;
    uint8_t level;
    uint8_t reserved[3];
} cases_access_set;

typedef struct cases_viewed {
    uint64_t conn;
    uint32_t person;
    uint32_t case_id;
    uint32_t profile;
    uint16_t items;
    uint8_t action;
    uint8_t outcome;
    uint8_t caller;
    uint8_t reserved[7];
} cases_viewed;

typedef struct cases_erased {
    uint32_t target;
    uint32_t editor;
    uint8_t target_kind;
    uint8_t reserved[5];
    uint16_t reason_bytes;
} cases_erased;

typedef struct cases_exported {
    uint32_t case_id;
    uint32_t editor;
    uint32_t bytes;
    uint32_t reserved;
    uint8_t hash[CASES_HASH_BYTES];
} cases_exported;

typedef struct cases_media_set {
    uint64_t bytes;
    uint32_t media;
    uint32_t owner;
    uint32_t editor;
    uint8_t owner_kind;
    uint8_t scope;
    uint8_t type;
    uint8_t parts;
    uint8_t hash[CASES_HASH_BYTES];
} cases_media_set;

typedef struct cases_media_part {
    uint8_t hash[CASES_HASH_BYTES];
} cases_media_part;

typedef struct cases_media_seen {
    uint64_t conn;
    uint32_t person;
    uint32_t media;
    uint32_t owner;
    uint8_t owner_kind;
    uint8_t act;
    uint8_t why;
    uint8_t reserved;
} cases_media_seen;

typedef struct cases_upload_opened {
    uint64_t conn;
    uint64_t bytes;
    uint32_t upload;
    uint32_t owner;
    uint32_t person;
    uint8_t owner_kind;
    uint8_t scope;
    uint8_t kind;
    uint8_t parts;
} cases_upload_opened;

typedef struct cases_rights_changed {
    uint32_t case_id;
    uint32_t person;
} cases_rights_changed;

typedef struct cases_article_upload {
    uint64_t conn;
    uint64_t bytes;
    uint32_t upload;
    uint32_t article;
    uint32_t person;
    uint8_t kind;
    uint8_t parts;
    uint8_t reserved[2];
} cases_article_upload;

typedef struct cases_media_removed {
    uint32_t media;
    uint32_t article;
    uint32_t editor;
} cases_media_removed;

_Static_assert(sizeof(cases_case_set) == 48, "cases_case_set is 48 bytes");
_Static_assert(sizeof(cases_related) == 16, "cases_related is 16 bytes");
_Static_assert(sizeof(cases_person_set) == 32, "cases_person_set is 32 bytes");
_Static_assert(sizeof(cases_person_role) == 16, "cases_person_role is 16 bytes");
_Static_assert(sizeof(cases_entry_added) == 56, "cases_entry_added is 56 bytes");
_Static_assert(sizeof(cases_action_set) == 24, "cases_action_set is 24 bytes");
_Static_assert(sizeof(cases_action_done) == 16, "cases_action_done is 16 bytes");
_Static_assert(sizeof(cases_outcome_set) == 104, "cases_outcome_set is 104 bytes");
_Static_assert(sizeof(cases_access_set) == 20, "cases_access_set is 20 bytes");
_Static_assert(sizeof(cases_viewed) == 32, "cases_viewed is 32 bytes");
_Static_assert(sizeof(cases_erased) == 16, "cases_erased is 16 bytes");
_Static_assert(sizeof(cases_exported) == 48, "cases_exported is 48 bytes");
_Static_assert(sizeof(cases_media_set) == 56, "cases_media_set is 56 bytes");
_Static_assert(sizeof(cases_media_part) == CASES_HASH_BYTES, "cases_media_part is 32 bytes");
_Static_assert(sizeof(cases_media_seen) == 24, "cases_media_seen is 24 bytes");
_Static_assert(sizeof(cases_upload_opened) == 32, "cases_upload_opened is 32 bytes");
_Static_assert(sizeof(cases_rights_changed) == 8, "cases_rights_changed is 8 bytes");
_Static_assert(sizeof(cases_article_upload) == 32, "cases_article_upload is 32 bytes");
_Static_assert(sizeof(cases_media_removed) == 12, "cases_media_removed is 12 bytes");
_Static_assert(offsetof(cases_case_set, event) == 28, "cases_case_set.event is at 28");
_Static_assert(offsetof(cases_outcome_set, series) == 40, "cases_outcome_set.series is at 40");

extern const ev_entry cases_case_set_entry;
extern const ev_entry cases_related_entry;
extern const ev_entry cases_person_set_entry;
extern const ev_entry cases_person_role_entry;
extern const ev_entry cases_entry_added_entry;
extern const ev_entry cases_action_set_entry;
extern const ev_entry cases_action_done_entry;
extern const ev_entry cases_outcome_set_entry;
extern const ev_entry cases_access_set_entry;
extern const ev_entry cases_viewed_entry;
extern const ev_entry cases_erased_entry;
extern const ev_entry cases_exported_entry;
extern const ev_entry cases_media_set_entry;
extern const ev_entry cases_media_seen_entry;
extern const ev_entry cases_upload_opened_entry;
extern const ev_entry cases_rights_changed_entry;
extern const ev_entry cases_article_upload_entry;
extern const ev_entry cases_media_removed_entry;
extern const ev_catalog cases_catalog;

extern const declare_tool cases_rows[CASES_TOOLS];
extern const declare_table cases_table;

#endif
