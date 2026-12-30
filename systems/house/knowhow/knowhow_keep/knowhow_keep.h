#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_KEEP_KNOWHOW_KEEP_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_KEEP_KNOWHOW_KEEP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_columns/knowhow_columns.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum {
    KNOWHOW_KEEP_ARTICLES = 512,
    KNOWHOW_KEEP_VERSIONS = 32,
    KNOWHOW_KEEP_POOL_BYTES = 2097152,
    KNOWHOW_KEEP_PARTS = 4,
    KNOWHOW_KEEP_GAPS = 3,
    KNOWHOW_KEEP_ID_TRIES = 16,
    KNOWHOW_KEEP_LINKS = 16,
    KNOWHOW_KEEP_READERS = 64
};

enum { KNOWHOW_PART_TITLE = 0, KNOWHOW_PART_BODY = 1, KNOWHOW_PART_STEPS = 2, KNOWHOW_PART_TAGS = 3 };

enum { KNOWHOW_KEEP_WAITING = 0, KNOWHOW_KEEP_STORED = 1 };

enum {
    KNOWHOW_KEEP_VERSION_BYTES = 80,
    KNOWHOW_KEEP_MARKS_BYTES = 152,
    KNOWHOW_KEEP_ARTICLE_BYTES = 2744,
    KNOWHOW_KEEP_BOOK_BYTES = 1404952,
    KNOWHOW_KEEP_ENTRY_BYTES = 24,
    KNOWHOW_KEEP_TEXT_BYTES = 2109456,
    KNOWHOW_KEEP_RECEIPT_BYTES = 16,
    KNOWHOW_KEEP_RECEIPTS_BYTES = 8464
};

typedef struct knowhow_keep_version {
    uint64_t seq;
    int64_t time_us;
    uint64_t starts;
    uint32_t number;
    uint32_t editor;
    uint16_t sizes[KNOWHOW_KEEP_PARTS];
    uint8_t flags;
    uint8_t stored;
    uint8_t reserved[6];
    uint8_t hash[KNOWHOW_HASH_BYTES];
} knowhow_keep_version;

typedef struct knowhow_keep_marks {
    uint32_t links[KNOWHOW_KEEP_LINKS];
    uint32_t checked_version;
    uint32_t checker;
    int32_t checked_day;
    uint32_t positions;
    uint8_t roles;
    uint8_t archived;
    uint8_t link_count;
    uint8_t everyone;
    uint8_t reader_count;
    uint8_t reserved[3];
    uint32_t readers[KNOWHOW_READERS_PEOPLE];
} knowhow_keep_marks;

typedef struct knowhow_keep_article {
    uint32_t article;
    uint32_t latest;
    uint32_t creator;
    uint16_t category;
    uint8_t access;
    uint8_t kept;
    int64_t created_us;
    int64_t changed_us;
    knowhow_keep_version versions[KNOWHOW_KEEP_VERSIONS];
    knowhow_keep_marks marks;
} knowhow_keep_article;

typedef struct knowhow_book {
    uint64_t seed;
    uint64_t starts;
    uint32_t count;
    uint32_t unapplied;
    knowhow_keep_article articles[KNOWHOW_KEEP_ARTICLES];
} knowhow_book;

typedef struct knowhow_text_entry {
    uint32_t article;
    uint32_t version;
    uint32_t start;
    uint32_t bytes;
    uint16_t sizes[KNOWHOW_KEEP_PARTS];
} knowhow_text_entry;

typedef struct knowhow_text {
    uint32_t count;
    uint32_t used;
    uint32_t dropped;
    uint32_t reserved;
    knowhow_text_entry entries[KNOWHOW_KEEP_ARTICLES];
    char pool[KNOWHOW_KEEP_POOL_BYTES];
} knowhow_text;

typedef struct knowhow_receipt {
    uint32_t article;
    uint32_t version;
    uint64_t readers;
} knowhow_receipt;

typedef struct knowhow_receipts {
    uint32_t count;
    uint32_t reader_count;
    uint32_t unapplied;
    uint32_t reserved;
    uint32_t readers[KNOWHOW_KEEP_READERS];
    knowhow_receipt receipts[KNOWHOW_KEEP_ARTICLES];
} knowhow_receipts;

typedef struct knowhow_keep_state {
    knowhow_book book;
    knowhow_text text;
    knowhow_receipts receipts;
} knowhow_keep_state;

typedef struct knowhow_keep_parts {
    core_str_t parts[KNOWHOW_KEEP_PARTS];
} knowhow_keep_parts;

typedef struct knowhow_keep_scratch {
    uint16_t matches[KNOWHOW_KEEP_ARTICLES];
    char plain[KNOWHOW_COLUMNS_PIECE_ROOM];
} knowhow_keep_scratch;

typedef enum knowhow_keep_want {
    KNOWHOW_KEEP_WANT_ALL = 0,
    KNOWHOW_KEEP_WANT_TO_READ = 1,
    KNOWHOW_KEEP_WANT_REST = 2
} knowhow_keep_want;

typedef struct knowhow_keep_read {
    const house_roles_book *roles;
    const knowhow_book *book;
    const knowhow_text *text;
    const knowhow_receipts *receipts;
    knowhow_keep_scratch *scratch;
    int64_t now_utc;
    uint32_t person;
    uint32_t article;
    uint32_t line;
    uint32_t begun;
    uint32_t before;
    knowhow_keep_want to_read;
    uint8_t rows;
    bool looks;
    bool may_press;
    uint8_t reserved[5];
} knowhow_keep_read;

_Static_assert(sizeof(knowhow_keep_version) == KNOWHOW_KEEP_VERSION_BYTES, "a kept version is 80 bytes");
_Static_assert(offsetof(knowhow_keep_version, hash) == 48, "knowhow_keep_version.hash is at 48");
_Static_assert(sizeof(knowhow_keep_marks) == KNOWHOW_KEEP_MARKS_BYTES, "the marks of an article are 152 bytes");
_Static_assert(sizeof(knowhow_keep_article) == KNOWHOW_KEEP_ARTICLE_BYTES, "a kept article is 2,744 bytes");
_Static_assert(offsetof(knowhow_keep_article, versions) == 32, "knowhow_keep_article.versions is at 32");
_Static_assert(offsetof(knowhow_keep_article, marks) == 2592, "knowhow_keep_article.marks is at 2,592");
_Static_assert(sizeof(knowhow_book) == KNOWHOW_KEEP_BOOK_BYTES, "knowhow.book is 1,404,952 bytes");
_Static_assert(sizeof(knowhow_text_entry) == KNOWHOW_KEEP_ENTRY_BYTES, "a text entry is 24 bytes");
_Static_assert(sizeof(knowhow_text) == KNOWHOW_KEEP_TEXT_BYTES, "knowhow.text is 2,109,456 bytes");
_Static_assert(sizeof(knowhow_receipt) == KNOWHOW_KEEP_RECEIPT_BYTES, "a receipt is 16 bytes");
_Static_assert(sizeof(knowhow_receipts) == KNOWHOW_KEEP_RECEIPTS_BYTES, "knowhow.receipts is 8,464 bytes");

extern const ev_module knowhow_keep_module;
extern const rows_table knowhow_keep_page_table;
extern const rows_table knowhow_keep_article_table;

__attribute__((warn_unused_result)) bool knowhow_keep_accepts(const knowhow_article_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) uint32_t knowhow_keep_total(const uint16_t *sizes);
__attribute__((warn_unused_result)) const knowhow_keep_article *knowhow_keep_find(const knowhow_book *book, uint32_t article);
__attribute__((warn_unused_result)) const knowhow_keep_version *knowhow_keep_version_of(const knowhow_keep_article *article, uint32_t version);
__attribute__((warn_unused_result)) const knowhow_keep_version *knowhow_keep_latest(const knowhow_keep_article *article);
__attribute__((warn_unused_result)) uint32_t knowhow_keep_kept(const knowhow_keep_article *article);
__attribute__((warn_unused_result)) uint32_t knowhow_keep_count(const knowhow_book *book);
__attribute__((warn_unused_result)) bool knowhow_keep_text_of(const knowhow_text *text, uint32_t article, const knowhow_keep_version *version,
                                                              knowhow_keep_parts *parts);
__attribute__((warn_unused_result)) uint32_t knowhow_keep_room(const knowhow_text *text, uint32_t article);
__attribute__((warn_unused_result)) uint32_t knowhow_keep_new_id(const knowhow_book *book, uint64_t salt);
__attribute__((warn_unused_result)) uint64_t knowhow_keep_mix(uint64_t value);
__attribute__((warn_unused_result)) uint32_t knowhow_keep_links(const knowhow_keep_article *article);
__attribute__((warn_unused_result)) bool knowhow_keep_linked(const knowhow_keep_article *article, uint32_t target);
__attribute__((warn_unused_result)) bool knowhow_keep_required(const knowhow_keep_article *article);
__attribute__((warn_unused_result)) bool knowhow_keep_named(const knowhow_keep_article *article, uint32_t person);
__attribute__((warn_unused_result)) const knowhow_receipt *knowhow_keep_receipt(const knowhow_receipts *receipts, uint32_t article);
__attribute__((warn_unused_result)) uint32_t knowhow_keep_reader(const knowhow_receipts *receipts, uint32_t person);
__attribute__((warn_unused_result)) bool knowhow_keep_has_read(const knowhow_receipts *receipts, uint32_t article, uint32_t version, uint32_t person);
__attribute__((warn_unused_result)) bool knowhow_keep_reader_room(const knowhow_receipts *receipts, uint32_t person);
__attribute__((warn_unused_result)) bool knowhow_keep_asked_of(const knowhow_keep_article *article, uint32_t person);
__attribute__((warn_unused_result)) bool knowhow_keep_list_collect(const knowhow_keep_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes);
__attribute__((warn_unused_result)) bool knowhow_keep_list_before(const knowhow_keep_read *read, core_str_t after, uint32_t *before);
__attribute__((warn_unused_result)) bool knowhow_keep_article_collect(const knowhow_keep_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes);
__attribute__((warn_unused_result)) bool knowhow_keep_sees(const knowhow_keep_read *read);
__attribute__((warn_unused_result)) core_str_t knowhow_keep_title(const knowhow_keep_read *read);
__attribute__((warn_unused_result)) bool knowhow_keep_from_text(core_str_t text, knowhow_keep_read *read);

#endif
