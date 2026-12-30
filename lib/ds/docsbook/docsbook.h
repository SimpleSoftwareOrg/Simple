#ifndef LIB_DS_DOCSBOOK_DOCSBOOK_H
#define LIB_DS_DOCSBOOK_DOCSBOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/docs/catalog/docs_catalog.h"
#include "lib/mod/docs/catalog/docs_read.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    DOCS_BOOK_DOCUMENTS = 4096,
    DOCS_BOOK_ALL = 131072,
    DOCS_BOOK_VERSIONS = 8,
    DOCS_BOOK_LINKS = 16384,
    DOCS_BOOK_TARGET_BYTES = 262144,
    DOCS_BOOK_REASON_BYTES = 1048576,
    DOCS_BOOK_WAITING = 1024,
    DOCS_BOOK_HANDED = 4096,
    DOCS_BOOK_ANSWERS = 4096,
    DOCS_BOOK_COMMITS = 256,
    DOCS_BOOK_CHAIN = 32,
    DOCS_BOOK_STAYS_DAYS = 7
};

enum { DOCS_TIME_NOT_KNOWN = -1 };

typedef enum docs_answer {
    DOCS_ALLOWED = 0,
    DOCS_NEWER_VERSION = DOCS_REFUSED_NEWER_VERSION,
    DOCS_NOT_THERE = DOCS_REFUSED_NOT_THERE,
    DOCS_OWNER_DECIDES = DOCS_REFUSED_OWNER_DECIDES,
    DOCS_CIRCLE = DOCS_REFUSED_CIRCLE,
    DOCS_OTHER_NOT_THERE = DOCS_REFUSED_OTHER_NOT_THERE,
    DOCS_STATE_FORBIDS = DOCS_REFUSED_STATE,
    DOCS_HAS_LEFT = DOCS_REFUSED_LEFT,
    DOCS_BOOK_IS_FULL = DOCS_REFUSED_BOOK_FULL,
    DOCS_LINKS_ARE_FULL = DOCS_REFUSED_LINKS_FULL,
    DOCS_TARGETS_ARE_FULL = DOCS_REFUSED_TARGETS_FULL,
    DOCS_LIST_IS_FULL = DOCS_REFUSED_LIST_FULL,
    DOCS_FIELDS_CONTRADICT = DOCS_REFUSED_FIELDS,
    DOCS_OLDER_PAPER = DOCS_REFUSED_OLDER_PAPER,
    DOCS_SAME_TEXT = DOCS_REFUSED_SAME_TEXT,
    DOCS_NOTHING_NEW = 32,
    DOCS_TOO_EARLY = 33,
    DOCS_NO_REASON = 34,
    DOCS_NOT_HIT = 35
} docs_answer;

typedef enum docs_way {
    DOCS_WAY_FREE = 0,
    DOCS_WAY_OLDER = 1,
    DOCS_WAY_NO_DESIGN = 2,
    DOCS_WAY_OTHER_FOLDER = 3,
    DOCS_WAY_ITEM_OPEN = 4,
    DOCS_WAY_DESIGN_WAITS = 5,
    DOCS_WAY_TWO_FILES = 6
} docs_way;

typedef enum docs_reason_is { DOCS_REASON_NONE = 0, DOCS_REASON_HERE = 1, DOCS_REASON_IN_THE_LOG = 2 } docs_reason_is;

enum {
    DOCS_TABLE_DOCUMENTS = 0,
    DOCS_TABLE_ALL = 1,
    DOCS_TABLE_LINKS = 2,
    DOCS_TABLE_TARGETS = 3,
    DOCS_TABLE_WAITING = 4,
    DOCS_TABLES = 5
};

typedef struct docs_limits {
    uint32_t documents;
    uint32_t all;
    uint32_t links;
    uint32_t target_bytes;
    uint32_t waiting;
    uint32_t reserved;
} docs_limits;

typedef struct docs_line {
    uint8_t digest[DOCS_DIGEST_BYTES];
    uint32_t version;
    uint32_t project;
    uint32_t by_document;
    uint8_t state;
    uint8_t kind;
    uint8_t class;
    uint8_t origin_and_mark;
} docs_line;

typedef struct docs_work {
    docs_item item;
    uint32_t number;
    uint32_t reserved;
} docs_work;

typedef struct docs_words {
    uint64_t place;
    uint32_t person;
    uint16_t bytes;
    uint8_t seal;
    uint8_t reserved;
} docs_words;

typedef struct docs_version_row {
    uint8_t digest[DOCS_DIGEST_BYTES];
    uint64_t run;
    int64_t written_us;
    docs_words why;
    uint32_t bytes;
    uint32_t brought_back;
    uint8_t author_kind;
    uint8_t origin;
    uint8_t how;
    uint8_t moved_in;
    uint8_t source_author;
    uint8_t reserved[3];
} docs_version_row;

typedef struct docs_slot {
    docs_work home;
    int64_t leaves_us;
    uint32_t document;
    uint8_t leaves_why;
    uint8_t reserved[3];
} docs_slot;

typedef struct docs_sheet {
    docs_work newest_work;
    uint64_t ask;
    uint64_t settled;
    uint64_t paper;
    uint64_t state_number;
    uint64_t doubt;
    uint64_t doubt_landed;
    uint64_t last_landed;
    int64_t state_us;
    int64_t closed_us;
    docs_words state_reason;
    uint8_t source_digest[DOCS_DIGEST_BYTES];
    uint32_t first_link;
    uint32_t folders;
    uint16_t source_part;
    uint16_t source_parts;
    uint16_t title_bytes;
    uint16_t doubt_folder;
    uint8_t closed_how;
    uint8_t settled_how;
    uint8_t reserved[6];
    uint8_t title[DOCS_TITLE_MOST];
    docs_version_row versions[DOCS_BOOK_VERSIONS];
} docs_sheet;

typedef struct docs_link {
    uint64_t since_number;
    docs_item item;
    uint32_t number;
    uint32_t version;
    uint32_t project;
    uint32_t text_place;
    uint32_t next;
    uint32_t document;
    uint16_t text_bytes;
    uint8_t relation;
    uint8_t target_kind;
    uint8_t makers;
    uint8_t reserved[3];
} docs_link;

typedef struct docs_paper_row {
    docs_paper_agreed paper;
    uint64_t number;
    int64_t at_us;
    int64_t closed_us;
    uint8_t closed_how;
    uint8_t why;
    uint8_t open;
    uint8_t reserved[5];
    uint8_t title[DOCS_TITLE_MOST];
} docs_paper_row;

typedef struct docs_handed {
    docs_item item;
    uint64_t settled;
    uint32_t next;
    uint16_t place;
    uint8_t reserved[2];
} docs_handed;

typedef struct docs_answered {
    uint64_t ask;
    uint64_t settled;
    uint64_t document_settled;
    uint32_t document;
    uint16_t place;
    uint16_t document_place;
} docs_answered;

typedef struct docs_commit {
    uint8_t commit[DOCS_DIGEST_BYTES];
    uint32_t project;
} docs_commit;

typedef struct docs_landing {
    docs_folders_landed landed;
    uint64_t number;
    unsigned char folders[DOCS_FOLDERS_BYTES_MOST];
} docs_landing;

typedef struct docs_counts {
    uint64_t passed_over;
    uint64_t reason_bytes;
    uint32_t all;
    uint32_t documents;
    uint32_t documents_end;
    uint32_t documents_free;
    uint32_t links;
    uint32_t links_end;
    uint32_t links_free;
    uint32_t target_bytes;
    uint32_t target_end;
    uint32_t waiting;
    uint32_t waiting_for_room;
    uint32_t waiting_in_the_log;
    uint32_t handed;
    uint32_t answered;
    uint32_t commits;
    uint32_t reserved;
} docs_counts;

typedef struct docs_book {
    docs_limits limits;
    docs_counts counts;
    docs_paper_row last_paper;
    docs_landing last_landing;
    docs_commit commits[DOCS_BOOK_COMMITS];
    uint32_t handed_first[DOCS_BOOK_HANDED];
    docs_handed handed[DOCS_BOOK_HANDED];
    docs_answered answered[DOCS_BOOK_ANSWERS];
    docs_paper_row waiting[DOCS_BOOK_WAITING];
    docs_link links[DOCS_BOOK_LINKS];
    docs_slot slots[DOCS_BOOK_DOCUMENTS];
    docs_sheet sheets[DOCS_BOOK_DOCUMENTS];
    unsigned char targets[DOCS_BOOK_TARGET_BYTES];
    unsigned char reasons[DOCS_BOOK_REASON_BYTES];
    uint32_t places[DOCS_BOOK_ALL];
    docs_line lines[DOCS_BOOK_ALL];
} docs_book;

typedef struct docs_record {
    const ev_entry *entry;
    const void *event;
    uint64_t number;
    int64_t time_us;
    uint32_t bytes;
    uint32_t reserved;
} docs_record;

typedef struct docs_leavers {
    int64_t now_us;
    uint32_t named;
    uint32_t reserved;
    docs_left next;
} docs_leavers;

typedef struct docs_chain {
    uint32_t documents[DOCS_BOOK_CHAIN];
    uint32_t count;
    bool more;
} docs_chain;

typedef struct docs_target {
    ev_bytes text;
    const uint8_t *digest;
} docs_target;

_Static_assert(sizeof(docs_line) == 48, "a line of the list of all is 48 bytes");
_Static_assert(sizeof(docs_version_row) == 80, "a version is 80 bytes");
_Static_assert(sizeof(docs_sheet) == 1008, "a document in the book is 1,008 bytes");
_Static_assert(sizeof(docs_slot) == 40, "and 40 bytes in the table that is searched");
_Static_assert(sizeof(docs_link) == 56, "a link is 56 bytes");
_Static_assert(sizeof(docs_paper_row) == 352, "a paper is 352 bytes");
_Static_assert(sizeof(docs_handed) == 32, "a hand-over is 32 bytes");
_Static_assert(sizeof(docs_answered) == 32, "an answer without an item is 32 bytes");

__attribute__((warn_unused_result)) docs_answer docs_book_check(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_book_fold(docs_book *book, const docs_record *record);

__attribute__((warn_unused_result)) const docs_line *docs_book_line(const docs_book *book, uint32_t document);
__attribute__((warn_unused_result)) bool docs_line_has_mark(const docs_line *line);
__attribute__((warn_unused_result)) uint8_t docs_line_origin(const docs_line *line);
__attribute__((warn_unused_result)) const docs_slot *docs_book_slot(const docs_book *book, uint32_t document);
__attribute__((warn_unused_result)) const docs_sheet *docs_book_sheet(const docs_book *book, uint32_t document);
__attribute__((warn_unused_result)) const docs_version_row *docs_book_version(const docs_book *book, uint32_t document, uint32_t version);
__attribute__((warn_unused_result)) docs_reason_is docs_book_reason(const docs_book *book, const docs_words *words, ev_bytes *text);

__attribute__((warn_unused_result)) const docs_link *docs_book_next_link(const docs_book *book, uint32_t document, const docs_link *after);
__attribute__((warn_unused_result)) docs_target docs_book_target(const docs_book *book, const docs_link *link);
void docs_book_replaced_by(const docs_book *book, uint32_t document, docs_chain *chain);
void docs_book_replaces(const docs_book *book, uint32_t document, docs_chain *chain);
__attribute__((warn_unused_result)) docs_way docs_book_gives_way(const docs_book *book, uint32_t older, uint32_t newer);

__attribute__((warn_unused_result)) const docs_paper_row *docs_book_waits(const docs_book *book, uint64_t after);
__attribute__((warn_unused_result)) int64_t docs_book_written_us(const docs_paper_row *row);
__attribute__((warn_unused_result)) uint32_t docs_book_answer(const docs_book *book, uint64_t ask);
__attribute__((warn_unused_result)) uint16_t docs_book_hit(const docs_book *book, uint32_t document);
__attribute__((warn_unused_result)) bool docs_book_leaver(const docs_book *book, docs_leavers *leavers);
__attribute__((warn_unused_result)) uint32_t docs_book_fill(const docs_book *book, uint32_t *fullest);
__attribute__((warn_unused_result)) bool docs_book_same_work(const docs_work *left, const docs_work *right);

#endif
