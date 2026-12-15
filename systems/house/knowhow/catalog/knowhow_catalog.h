#ifndef SYSTEMS_HOUSE_KNOWHOW_CATALOG_KNOWHOW_CATALOG_H
#define SYSTEMS_HOUSE_KNOWHOW_CATALOG_KNOWHOW_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    KNOWHOW_SCOPE = 1,
    KNOWHOW_ARTICLE_SET = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 0,
    KNOWHOW_BODY_STORED = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 1,
    KNOWHOW_MEDIA_ATTACHED = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 2,
    KNOWHOW_LINKED = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 3,
    KNOWHOW_CHECKED = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 4,
    KNOWHOW_ARCHIVED = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 5,
    KNOWHOW_REQUIRED_SET = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 6,
    KNOWHOW_READ = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 7,
    KNOWHOW_CLOCK_TICK = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 8,
    KNOWHOW_CALL_ASKED = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 9,
    KNOWHOW_CALL_REPLY = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 10,
    KNOWHOW_DECLARE_ROW = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 11,
    KNOWHOW_CLOCK_WAKE = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 12,
    KNOWHOW_IO_BLOB_PART = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 13,
    KNOWHOW_IO_BLOB_CLOSE = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 14,
    KNOWHOW_IO_BLOB_STORED = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 15,
    KNOWHOW_VERSION_WANTED = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 16,
    KNOWHOW_READERS_SET = KNOWHOW_SCOPE * EV_SCOPE_KINDS + 17
};

enum { KNOWHOW_ENTRY_COUNT = 18, KNOWHOW_OWN_COUNT = 10, KNOWHOW_LIBRARY_COUNT = 4, KNOWHOW_TOOLS = 13 };

enum {
    KNOWHOW_TOOL_STATUS = 0,
    KNOWHOW_TOOL_CREATE = 1,
    KNOWHOW_TOOL_UPDATE = 2,
    KNOWHOW_TOOL_GET = 3,
    KNOWHOW_TOOL_LIST = 4,
    KNOWHOW_TOOL_SEARCH = 5,
    KNOWHOW_TOOL_HISTORY = 6,
    KNOWHOW_TOOL_RESTORE = 7,
    KNOWHOW_TOOL_LINK = 8,
    KNOWHOW_TOOL_CHECK = 9,
    KNOWHOW_TOOL_ARCHIVE = 10,
    KNOWHOW_TOOL_REQUIRE = 11,
    KNOWHOW_TOOL_READ = 12,
    KNOWHOW_TOOL_COUNT = 13
};

enum {
    KNOWHOW_TEXT_MAX = 60000,
    KNOWHOW_TITLE_MIN = 1,
    KNOWHOW_TITLE_MAX = 160,
    KNOWHOW_STEPS_MAX = 16000,
    KNOWHOW_TAGS_MAX = 512,
    KNOWHOW_CAPTION_MAX = 512,
    KNOWHOW_CATEGORY_MAX = 255,
    KNOWHOW_DAY_MIN = 10957,
    KNOWHOW_DAY_MAX = 47481,
    KNOWHOW_HASH_BYTES = 32
};

enum { KNOWHOW_ACCESS_STAFF = 1, KNOWHOW_ACCESS_OWNERS = 2 };

enum { KNOWHOW_FLAG_RESTORED = 1, KNOWHOW_FLAGS_ALL = 1 };

enum { KNOWHOW_ROLE_BAR = 1, KNOWHOW_ROLE_DOOR = 2, KNOWHOW_ROLES_ALL = 3 };

typedef struct knowhow_article_set {
    uint32_t article;
    uint32_t version;
    uint32_t editor;
    uint16_t category;
    uint8_t access;
    uint8_t flags;
    uint16_t title_bytes;
    uint16_t body_bytes;
    uint16_t steps_bytes;
    uint16_t tags_bytes;
} knowhow_article_set;

typedef struct knowhow_body_stored {
    uint32_t article;
    uint32_t version;
    uint32_t bytes;
    uint32_t reserved;
    uint8_t hash[KNOWHOW_HASH_BYTES];
} knowhow_body_stored;

typedef struct knowhow_media_attached {
    uint32_t article;
    uint32_t media;
    uint32_t editor;
    uint16_t caption_bytes;
    uint8_t attached;
    uint8_t reserved;
} knowhow_media_attached;

typedef struct knowhow_linked {
    uint32_t article;
    uint32_t target;
    uint32_t editor;
    uint8_t linked;
    uint8_t reserved[3];
} knowhow_linked;

typedef struct knowhow_checked {
    uint32_t article;
    uint32_t version;
    uint32_t checker;
    int32_t day;
} knowhow_checked;

typedef struct knowhow_archived {
    uint32_t article;
    uint32_t editor;
    uint8_t archived;
    uint8_t reserved[3];
} knowhow_archived;

typedef struct knowhow_required_set {
    uint32_t article;
    uint32_t editor;
    uint32_t positions;
    uint8_t roles;
    uint8_t reserved[3];
} knowhow_required_set;

enum { KNOWHOW_READERS_PEOPLE = 16 };

typedef struct knowhow_readers_set {
    uint32_t article;
    uint32_t editor;
    uint8_t everyone;
    uint8_t count;
    uint8_t reserved[2];
    uint32_t people[KNOWHOW_READERS_PEOPLE];
} knowhow_readers_set;

typedef struct knowhow_read {
    uint32_t article;
    uint32_t version;
    uint32_t person;
} knowhow_read;

typedef struct knowhow_version_wanted {
    call_ticket ticket;
    uint32_t article;
    uint32_t version;
    uint32_t offset;
    uint32_t bytes;
    uint8_t hash[KNOWHOW_HASH_BYTES];
} knowhow_version_wanted;

_Static_assert(sizeof(knowhow_article_set) == 24, "knowhow_article_set is 24 bytes");
_Static_assert(sizeof(knowhow_body_stored) == 48, "knowhow_body_stored is 48 bytes");
_Static_assert(sizeof(knowhow_media_attached) == 16, "knowhow_media_attached is 16 bytes");
_Static_assert(sizeof(knowhow_linked) == 16, "knowhow_linked is 16 bytes");
_Static_assert(sizeof(knowhow_checked) == 16, "knowhow_checked is 16 bytes");
_Static_assert(sizeof(knowhow_archived) == 12, "knowhow_archived is 12 bytes");
_Static_assert(sizeof(knowhow_required_set) == 16, "knowhow_required_set is 16 bytes");
_Static_assert(sizeof(knowhow_read) == 12, "knowhow_read is 12 bytes");
_Static_assert(sizeof(knowhow_version_wanted) == 64, "knowhow_version_wanted is 64 bytes");
_Static_assert(offsetof(knowhow_version_wanted, hash) == 32, "knowhow_version_wanted.hash is at 32");
_Static_assert(sizeof(knowhow_readers_set) == 76, "knowhow_readers_set is 76 bytes");
_Static_assert(offsetof(knowhow_readers_set, people) == 12, "knowhow_readers_set.people is at 12");

extern const ev_entry knowhow_article_set_entry;
extern const ev_entry knowhow_body_stored_entry;
extern const ev_entry knowhow_media_attached_entry;
extern const ev_entry knowhow_linked_entry;
extern const ev_entry knowhow_checked_entry;
extern const ev_entry knowhow_archived_entry;
extern const ev_entry knowhow_required_set_entry;
extern const ev_entry knowhow_read_entry;
extern const ev_entry knowhow_version_wanted_entry;
extern const ev_entry knowhow_readers_set_entry;
extern const ev_catalog knowhow_catalog;

extern const declare_tool knowhow_rows[KNOWHOW_TOOLS];
extern const declare_table knowhow_table;

#endif
