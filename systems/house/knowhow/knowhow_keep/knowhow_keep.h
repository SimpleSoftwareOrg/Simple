#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_KEEP_KNOWHOW_KEEP_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_KEEP_KNOWHOW_KEEP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"

enum {
    KNOWHOW_KEEP_ARTICLES = 512,
    KNOWHOW_KEEP_VERSIONS = 32,
    KNOWHOW_KEEP_POOL_BYTES = 2097152,
    KNOWHOW_KEEP_PARTS = 4,
    KNOWHOW_KEEP_GAPS = 3,
    KNOWHOW_KEEP_ID_TRIES = 16
};

enum { KNOWHOW_PART_TITLE = 0, KNOWHOW_PART_BODY = 1, KNOWHOW_PART_STEPS = 2, KNOWHOW_PART_TAGS = 3 };

enum { KNOWHOW_KEEP_WAITING = 0, KNOWHOW_KEEP_STORED = 1 };

enum {
    KNOWHOW_KEEP_VERSION_BYTES = 80,
    KNOWHOW_KEEP_ARTICLE_BYTES = 2592,
    KNOWHOW_KEEP_BOOK_BYTES = 1327128,
    KNOWHOW_KEEP_ENTRY_BYTES = 24,
    KNOWHOW_KEEP_TEXT_BYTES = 2109456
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

typedef struct knowhow_keep_state {
    knowhow_book book;
    knowhow_text text;
} knowhow_keep_state;

typedef struct knowhow_keep_parts {
    core_str_t parts[KNOWHOW_KEEP_PARTS];
} knowhow_keep_parts;

_Static_assert(sizeof(knowhow_keep_version) == KNOWHOW_KEEP_VERSION_BYTES, "a kept version is 80 bytes");
_Static_assert(offsetof(knowhow_keep_version, hash) == 48, "knowhow_keep_version.hash is at 48");
_Static_assert(sizeof(knowhow_keep_article) == KNOWHOW_KEEP_ARTICLE_BYTES, "a kept article is 2,592 bytes");
_Static_assert(offsetof(knowhow_keep_article, versions) == 32, "knowhow_keep_article.versions is at 32");
_Static_assert(sizeof(knowhow_book) == KNOWHOW_KEEP_BOOK_BYTES, "knowhow.book is 1,327,128 bytes");
_Static_assert(sizeof(knowhow_text_entry) == KNOWHOW_KEEP_ENTRY_BYTES, "a text entry is 24 bytes");
_Static_assert(sizeof(knowhow_text) == KNOWHOW_KEEP_TEXT_BYTES, "knowhow.text is 2,109,456 bytes");

extern const ev_module knowhow_keep_module;

bool knowhow_keep_accepts(const knowhow_article_set *event, uint32_t tail_bytes);
uint32_t knowhow_keep_total(const uint16_t *sizes);
const knowhow_keep_article *knowhow_keep_find(const knowhow_book *book, uint32_t article);
const knowhow_keep_version *knowhow_keep_version_of(const knowhow_keep_article *article, uint32_t version);
const knowhow_keep_version *knowhow_keep_latest(const knowhow_keep_article *article);
uint32_t knowhow_keep_kept(const knowhow_keep_article *article);
uint32_t knowhow_keep_count(const knowhow_book *book);
bool knowhow_keep_text_of(const knowhow_text *text, uint32_t article, const knowhow_keep_version *version,
                          knowhow_keep_parts *parts);
uint32_t knowhow_keep_room(const knowhow_text *text, uint32_t article);
uint32_t knowhow_keep_new_id(const knowhow_book *book, uint64_t salt);
uint64_t knowhow_keep_mix(uint64_t value);

#endif
