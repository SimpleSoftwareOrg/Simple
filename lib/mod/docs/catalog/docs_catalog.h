#ifndef LIB_MOD_DOCS_CATALOG_DOCS_CATALOG_H
#define LIB_MOD_DOCS_CATALOG_DOCS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    DOCS_DIGEST_BYTES = 32,
    DOCS_SHORT_ID_BYTES = 20,
    DOCS_TEXT_MOST = 65536,
    DOCS_TITLE_MOST = 200,
    DOCS_WHY_PLAIN_MOST = 256,
    DOCS_WHY_MOST = 296,
    DOCS_SEAL_ADDS = 28,
    DOCS_TARGET_MOST = 512,
    DOCS_FOLDERS_BYTES_MOST = 8192,
    DOCS_FORM_REASON_MOST = 63
};

enum { DOCS_TITLE_TAIL_MOST = 240, DOCS_WHY_TAIL_MOST = 552, DOCS_TARGET_TAIL_MOST = 552, DOCS_WANTED_TAIL_MOST = 792 };

enum { DOCS_PLAN = 1, DOCS_DESIGN = 2, DOCS_DECISION = 3, DOCS_RESEARCH = 4, DOCS_REPORT = 5, DOCS_RUNBOOK = 6 };

enum { DOCS_FOR_TEAM = 1, DOCS_FOR_OWNER = 2 };

enum { DOCS_BY_OWNER = 1, DOCS_BY_USER = 2, DOCS_BY_AGENT = 3, DOCS_BY_PROGRAM = 4, DOCS_BY_OUTSIDE = 5 };

enum { DOCS_FROM_OWNER = 1, DOCS_FROM_USER = 2, DOCS_FROM_FACTORY = 3, DOCS_FROM_FOREIGN = 4 };

enum { DOCS_DRAFT = 1, DOCS_CURRENT = 2, DOCS_REPLACED = 3, DOCS_WITHDRAWN = 4 };

enum {
    DOCS_CAUSE_CALL = 1,
    DOCS_CAUSE_APPROVED = 2,
    DOCS_CAUSE_PERSON = 3,
    DOCS_CAUSE_SILENCE = 4,
    DOCS_CAUSE_STANDING_YES = 5,
    DOCS_CAUSE_AGENT = 6,
    DOCS_CAUSE_NEWER_DESIGN = 7,
    DOCS_CAUSE_MOVED_IN = 8
};

enum { DOCS_HOW_APPROVED = 1, DOCS_HOW_PERSON = 2, DOCS_HOW_SILENCE = 3, DOCS_HOW_STANDING_YES = 4, DOCS_HOW_AGENT = 5 };

enum {
    DOCS_ABOUT = 1,
    DOCS_DESCRIBES = 2,
    DOCS_SOURCE = 3,
    DOCS_SHOWS = 4,
    DOCS_NAMES = 5,
    DOCS_FOLLOWS = 6,
    DOCS_WOULD_REPLACE = 7
};

enum {
    DOCS_TARGET_DOCUMENT = 1,
    DOCS_TARGET_ITEM = 2,
    DOCS_TARGET_FOLDER = 3,
    DOCS_TARGET_ADDRESS = 4,
    DOCS_TARGET_PAGES = 5
};

enum { DOCS_MADE_BY_CALL = 1, DOCS_MADE_BY_TEXT = 2, DOCS_MADE_BY_APPROVAL = 3 };

enum { DOCS_LEFT_REPLACED = 1, DOCS_LEFT_WITHDRAWN = 2, DOCS_LEFT_DECISION = 3, DOCS_LEFT_DESIGN = 4 };

enum { DOCS_WAY_IN_THE_CALL = 1, DOCS_WAY_LAID_DOWN = 2 };

enum {
    DOCS_TAKEN = 1,
    DOCS_TAKEN_KEY = 2,
    DOCS_TAKEN_NOT_LOOKED = 3,
    DOCS_TAKEN_NO_FILE = 4,
    DOCS_TAKEN_TOO_LONG = 5,
    DOCS_TAKEN_OTHER_DIGEST = 6,
    DOCS_TAKEN_NO_ANSWER = 7,
    DOCS_TAKEN_STORE = 8
};

enum { DOCS_PAPER_DESIGN = 1, DOCS_PAPER_DECISION = 2, DOCS_PAPER_PAGES = 3 };

enum { DOCS_WAITS_FOR_ROOM = 1, DOCS_WAITS_FOR_DESIGN = 2, DOCS_WAITS_IN_THE_LOG = 3 };

enum {
    DOCS_CLOSED_APPROVED = 1,
    DOCS_CLOSED_DONE = 2,
    DOCS_CLOSED_DROPPED = 3,
    DOCS_CLOSED_DOUBLE = 4,
    DOCS_CLOSED_REPLACED = 5,
    DOCS_CLOSED_ALREADY_DONE = 6,
    DOCS_CLOSED_HOW_MOST = 16
};

enum { DOCS_LANDED_BY_PROGRAM = 1, DOCS_LANDED_BY_ORDER = 2 };

enum {
    DOCS_REFUSED_NEWER_VERSION = 1,
    DOCS_REFUSED_NOT_THERE = 2,
    DOCS_REFUSED_NOT_SEEN = 3,
    DOCS_REFUSED_OWNER_DECIDES = 4,
    DOCS_REFUSED_CIRCLE = 5,
    DOCS_REFUSED_OTHER_NOT_THERE = 6,
    DOCS_REFUSED_STATE = 7,
    DOCS_REFUSED_LEFT = 8,
    DOCS_REFUSED_BOOK_FULL = 9,
    DOCS_REFUSED_LINKS_FULL = 10,
    DOCS_REFUSED_TARGETS_FULL = 11,
    DOCS_REFUSED_LIST_FULL = 12,
    DOCS_REFUSED_STORE = 13,
    DOCS_REFUSED_BAD_TEXT = 14,
    DOCS_REFUSED_BAD_FORM = 15,
    DOCS_REFUSED_TOO_MANY_SAVES = 16,
    DOCS_REFUSED_FIELDS = 17,
    DOCS_REFUSED_PAGES_ALONE = 18,
    DOCS_REFUSED_CALLER = 19,
    DOCS_REFUSED_OLDER_PAPER = 20,
    DOCS_REFUSED_SAME_TEXT = 21
};

enum {
    DOCS_WHAT_WRITE = 1,
    DOCS_WHAT_STATE = 2,
    DOCS_WHAT_LINK = 3,
    DOCS_WHAT_CONFIRM = 4,
    DOCS_WHAT_CHANGE = 5,
    DOCS_WHAT_PAPER = 6,
    DOCS_WHAT_FORM = 7,
    DOCS_WHAT_LANDING = 8
};

enum { DOCS_CHANGED_TITLE = 1, DOCS_CHANGED_PROJECT = 2, DOCS_CHANGED_KIND = 4, DOCS_CHANGED_CLASS = 8, DOCS_CHANGED_ALL = 15 };

typedef struct docs_item {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} docs_item;

typedef struct docs_opened {
    docs_item item;
    uint64_t call;
    uint64_t agreed;
    uint64_t ask;
    uint64_t run;
    uint8_t source_digest[DOCS_DIGEST_BYTES];
    uint32_t document;
    uint32_t project;
    uint32_t item_number;
    uint32_t person;
    uint16_t source_part;
    uint16_t source_parts;
    uint16_t title_bytes;
    uint8_t kind;
    uint8_t class;
    uint8_t author_kind;
    uint8_t title_seal;
    uint8_t spare[6];
} docs_opened;

typedef struct docs_version_set {
    uint64_t call;
    uint64_t agreed;
    uint64_t settled;
    uint64_t run;
    docs_item item;
    int64_t written_us;
    uint8_t digest[DOCS_DIGEST_BYTES];
    uint32_t document;
    uint32_t version;
    uint32_t base;
    uint32_t bytes;
    uint32_t brought_back;
    uint32_t merged;
    uint32_t item_number;
    uint32_t person;
    uint16_t why_bytes;
    uint8_t author_kind;
    uint8_t why_seal;
    uint8_t text_seal;
    uint8_t moved_in;
    uint8_t source_author;
    uint8_t how;
    uint8_t origin;
    uint8_t spare[7];
} docs_version_set;

typedef struct docs_state_set {
    uint64_t call;
    uint64_t settled;
    uint64_t run;
    docs_item item;
    uint32_t document;
    uint32_t by_document;
    uint32_t version;
    uint32_t item_number;
    uint32_t person;
    uint16_t reason_bytes;
    uint8_t state;
    uint8_t before;
    uint8_t cause;
    uint8_t author_kind;
    uint8_t reason_seal;
    uint8_t spare[5];
} docs_state_set;

typedef struct docs_linked {
    uint64_t call;
    uint64_t run;
    docs_item target_item;
    uint8_t target_digest[DOCS_DIGEST_BYTES];
    uint32_t document;
    uint32_t version;
    uint32_t target_number;
    uint32_t target_version;
    uint32_t target_project;
    uint32_t person;
    uint16_t target_bytes;
    uint8_t relation;
    uint8_t target_kind;
    uint8_t is_on;
    uint8_t made_by;
    uint8_t author_kind;
    uint8_t target_seal;
    uint8_t spare[8];
} docs_linked;

typedef struct docs_checked {
    uint64_t call;
    uint64_t run;
    uint64_t seen;
    uint32_t document;
    uint32_t version;
    uint32_t person;
    uint8_t author_kind;
    uint8_t spare[3];
} docs_checked;

typedef struct docs_doubted {
    uint64_t landed;
    uint32_t document;
    uint32_t version;
    uint16_t folder;
    uint16_t spare;
    uint32_t left_out;
} docs_doubted;

typedef struct docs_left {
    int64_t since_us;
    uint32_t document;
    uint8_t why;
    uint8_t early;
    uint16_t spare;
} docs_left;

typedef struct docs_text_wanted {
    uint64_t call;
    uint64_t answer_to;
    uint64_t run;
    docs_item item;
    int64_t written_us;
    uint8_t digest[DOCS_DIGEST_BYTES];
    uint8_t source_digest[DOCS_DIGEST_BYTES];
    uint32_t document;
    uint32_t base;
    uint32_t project;
    uint32_t item_number;
    uint32_t person;
    uint16_t source_part;
    uint16_t source_parts;
    uint16_t title_bytes;
    uint16_t why_bytes;
    uint8_t way;
    uint8_t kind;
    uint8_t class;
    uint8_t state;
    uint8_t author_kind;
    uint8_t why_seal;
    uint8_t title_seal;
    uint8_t moved_in;
    uint8_t source_author;
    uint8_t origin;
    uint8_t spare[2];
} docs_text_wanted;

typedef struct docs_text_taken {
    uint64_t wanted;
    uint8_t digest[DOCS_DIGEST_BYTES];
    uint32_t bytes;
    uint8_t result;
    uint8_t spare[3];
} docs_text_taken;

typedef struct docs_paper_agreed {
    docs_item item;
    uint64_t settled;
    uint64_t ask;
    uint64_t paper;
    uint64_t run;
    int64_t agreed_us;
    uint8_t digest[DOCS_DIGEST_BYTES];
    uint32_t bytes;
    uint32_t project;
    uint32_t item_number;
    uint32_t person;
    uint16_t title_bytes;
    uint16_t place;
    uint16_t papers;
    uint8_t kind;
    uint8_t class;
    uint8_t author_kind;
    uint8_t how;
    uint8_t variant;
    uint8_t title_seal;
    uint8_t origin;
    uint8_t spare[3];
} docs_paper_agreed;

typedef struct docs_paper_waits {
    uint64_t agreed;
    docs_item item;
    uint64_t settled;
    uint64_t ask;
    uint64_t paper;
    uint64_t run;
    int64_t agreed_us;
    uint8_t digest[DOCS_DIGEST_BYTES];
    uint32_t bytes;
    uint32_t project;
    uint32_t item_number;
    uint32_t person;
    uint16_t title_bytes;
    uint16_t place;
    uint16_t papers;
    uint8_t kind;
    uint8_t class;
    uint8_t author_kind;
    uint8_t how;
    uint8_t variant;
    uint8_t title_seal;
    uint8_t origin;
    uint8_t why;
    uint8_t spare[2];
} docs_paper_waits;

typedef struct docs_item_closed {
    docs_item item;
    uint64_t closed;
    uint32_t item_number;
    uint32_t project;
    uint32_t person;
    uint8_t how;
    uint8_t spare[3];
} docs_item_closed;

typedef struct docs_folders_landed {
    uint64_t call;
    int64_t landed_us;
    uint64_t landing;
    docs_item item;
    uint8_t commit[DOCS_DIGEST_BYTES];
    uint32_t project;
    uint32_t item_number;
    uint16_t folders_bytes;
    uint16_t folders;
    uint8_t id_bytes;
    uint8_t joined;
    uint8_t source;
    uint8_t spare;
} docs_folders_landed;

typedef struct docs_refused {
    uint64_t about;
    uint32_t document;
    uint32_t newest;
    uint32_t other;
    uint32_t line;
    uint8_t reason;
    uint8_t form_reason;
    uint8_t what;
    uint8_t held;
    uint32_t version;
    uint8_t spare[8];
} docs_refused;

typedef struct docs_version_wanted {
    uint64_t call;
    uint64_t answer_to;
    uint8_t digest[DOCS_DIGEST_BYTES];
    uint32_t document;
    uint32_t version;
    uint32_t offset;
    uint32_t bytes;
    uint64_t run;
} docs_version_wanted;

typedef struct docs_changed {
    uint64_t call;
    uint64_t run;
    uint32_t document;
    uint32_t project;
    uint32_t person;
    uint16_t title_bytes;
    uint8_t kind;
    uint8_t class;
    uint8_t author_kind;
    uint8_t said;
    uint8_t title_seal;
    uint8_t spare[5];
} docs_changed;

extern const ev_entry docs_opened_entry;
extern const ev_entry docs_version_set_entry;
extern const ev_entry docs_state_set_entry;
extern const ev_entry docs_linked_entry;
extern const ev_entry docs_checked_entry;
extern const ev_entry docs_doubted_entry;
extern const ev_entry docs_left_entry;
extern const ev_entry docs_text_wanted_entry;
extern const ev_entry docs_text_taken_entry;
extern const ev_entry docs_paper_agreed_entry;
extern const ev_entry docs_paper_waits_entry;
extern const ev_entry docs_item_closed_entry;
extern const ev_entry docs_folders_landed_entry;
extern const ev_entry docs_refused_entry;
extern const ev_entry docs_version_wanted_entry;
extern const ev_entry docs_changed_entry;
extern const ev_catalog docs_library;

_Static_assert(sizeof(docs_opened) == 112, "docs.opened has a fixed part of 112 bytes");
_Static_assert(sizeof(docs_version_set) == 136, "docs.version_set has a fixed part of 136 bytes");
_Static_assert(sizeof(docs_state_set) == 72, "docs.state_set has a fixed part of 72 bytes");
_Static_assert(sizeof(docs_linked) == 104, "docs.linked has a fixed part of 104 bytes");
_Static_assert(sizeof(docs_checked) == 40, "docs.checked has a fixed part of 40 bytes");
_Static_assert(sizeof(docs_doubted) == 24, "docs.doubted has a fixed part of 24 bytes");
_Static_assert(sizeof(docs_left) == 16, "docs.left has a fixed part of 16 bytes");
_Static_assert(sizeof(docs_text_wanted) == 152, "docs.text_wanted has a fixed part of 152 bytes");
_Static_assert(sizeof(docs_text_taken) == 48, "docs.text_taken has a fixed part of 48 bytes");
_Static_assert(sizeof(docs_paper_agreed) == 120, "docs.paper_agreed has a fixed part of 120 bytes");
_Static_assert(sizeof(docs_paper_waits) == 128, "docs.paper_waits has a fixed part of 128 bytes");
_Static_assert(sizeof(docs_item_closed) == 40, "docs.item_closed has a fixed part of 40 bytes");
_Static_assert(sizeof(docs_folders_landed) == 88, "docs.folders_landed has a fixed part of 88 bytes");
_Static_assert(sizeof(docs_refused) == 40, "docs.refused has a fixed part of 40 bytes");
_Static_assert(sizeof(docs_version_wanted) == 72, "docs.version_wanted has a fixed part of 72 bytes");
_Static_assert(sizeof(docs_changed) == 40, "docs.changed has a fixed part of 40 bytes");

#endif
