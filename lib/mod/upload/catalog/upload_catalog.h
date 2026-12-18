#ifndef LIB_MOD_UPLOAD_CATALOG_UPLOAD_CATALOG_H
#define LIB_MOD_UPLOAD_CATALOG_UPLOAD_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    UPLOAD_ASKED_BYTES = 40,
    UPLOAD_PART_PUT_BYTES = 32,
    UPLOAD_FINISHED_BYTES = 64,
    UPLOAD_ANSWER_BYTES = 40,
    UPLOAD_SERVE_BYTES = 32,
    UPLOAD_SENT_BYTES = 32,
    UPLOAD_REVOKED_BYTES = 16,
    UPLOAD_SWEEP_BYTES = 8,
    UPLOAD_ARTICLE_ASKED_BYTES = 32
};

enum {
    UPLOAD_HASH_BYTES = 32,
    UPLOAD_PART_BYTES = 1048576,
    UPLOAD_PARTS_MAX = 64,
    UPLOAD_PART_LAST = 63,
    UPLOAD_EMAIL_MAX = 255,
    UPLOAD_STATUS_LOW = 200,
    UPLOAD_STATUS_HIGH = 599
};

enum {
    UPLOAD_ASKED_RESERVED = 2,
    UPLOAD_PUT_RESERVED = 5,
    UPLOAD_ANSWER_RESERVED = 5,
    UPLOAD_SENT_RESERVED = 3
};

enum {
    UPLOAD_ASK_OPEN = 1,
    UPLOAD_ASK_PART = 2,
    UPLOAD_ASK_DONE = 3,
    UPLOAD_ASK_GET = 4,
    UPLOAD_ASK_EXPORT = 5,
    UPLOAD_ASK_ORIGINAL = 6
};

enum { UPLOAD_KIND_NONE = 0, UPLOAD_KIND_IMAGE = 1, UPLOAD_KIND_VIDEO = 2 };

enum { UPLOAD_SCOPE_NONE = 0, UPLOAD_SCOPE_STAFF = 1, UPLOAD_SCOPE_OWNERS = 2, UPLOAD_SCOPE_CASE = 3 };

enum {
    UPLOAD_PUT_OK = 0,
    UPLOAD_PUT_INCOMPLETE = 1,
    UPLOAD_PUT_REFUSED = 2,
    UPLOAD_PUT_FULL = 3,
    UPLOAD_PUT_NO_ROOM = 4,
    UPLOAD_PUT_DISK = 5,
    UPLOAD_PUT_BUSY = 6,
    UPLOAD_PUT_CUT = 7
};

enum {
    UPLOAD_TYPE_UNKNOWN = 0,
    UPLOAD_TYPE_JPEG = 1,
    UPLOAD_TYPE_PNG = 2,
    UPLOAD_TYPE_WEBP = 3,
    UPLOAD_TYPE_MP4 = 4,
    UPLOAD_TYPE_WEBM = 5,
    UPLOAD_TYPE_MARKDOWN = 6,
    UPLOAD_TYPE_QUICKTIME = 7
};

enum { UPLOAD_STORE_MEDIA = 1, UPLOAD_STORE_EXPORTS = 2 };

enum { UPLOAD_SENT_WHOLE = 0, UPLOAD_SENT_CUT = 1, UPLOAD_SENT_MISSING = 2 };

typedef struct upload_hash {
    uint8_t hash[UPLOAD_HASH_BYTES];
} upload_hash;

typedef struct upload_asked {
    uint64_t starts;
    uint64_t conn;
    uint64_t bytes;
    uint32_t number;
    uint32_t case_id;
    uint16_t email_bytes;
    uint8_t route;
    uint8_t kind;
    uint8_t scope;
    uint8_t part;
    uint8_t reserved[UPLOAD_ASKED_RESERVED];
} upload_asked;

typedef struct upload_part_put {
    uint64_t starts;
    uint64_t conn;
    uint32_t upload;
    uint32_t bytes;
    uint8_t outcome;
    uint8_t part;
    uint8_t type;
    uint8_t reserved[UPLOAD_PUT_RESERVED];
} upload_part_put;

typedef struct upload_finished {
    uint64_t starts;
    uint64_t conn;
    uint64_t bytes;
    uint32_t upload;
    uint8_t outcome;
    uint8_t parts;
    uint8_t type;
    uint8_t reserved;
    uint8_t hash[UPLOAD_HASH_BYTES];
} upload_finished;

typedef struct upload_answer {
    uint64_t starts;
    uint64_t conn;
    uint64_t bytes;
    uint32_t upload;
    uint32_t media;
    uint16_t status;
    uint8_t parts;
    uint8_t reserved[UPLOAD_ANSWER_RESERVED];
} upload_answer;

typedef struct upload_serve {
    uint64_t starts;
    uint64_t conn;
    uint64_t bytes;
    uint32_t media;
    uint8_t type;
    uint8_t store;
    uint8_t parts;
    uint8_t reserved;
} upload_serve;

typedef struct upload_sent {
    uint64_t starts;
    uint64_t conn;
    uint64_t bytes;
    uint32_t media;
    uint8_t outcome;
    uint8_t reserved[UPLOAD_SENT_RESERVED];
} upload_sent;

typedef struct upload_revoked {
    uint64_t starts;
    uint64_t conn;
} upload_revoked;

typedef struct upload_sweep {
    uint64_t starts;
} upload_sweep;

typedef struct upload_article_asked {
    uint64_t starts;
    uint64_t conn;
    uint64_t bytes;
    uint32_t article;
    uint16_t email_bytes;
    uint8_t kind;
    uint8_t reserved;
} upload_article_asked;

_Static_assert(sizeof(upload_hash) == UPLOAD_HASH_BYTES, "upload_hash is 32 bytes");

_Static_assert(sizeof(upload_asked) == UPLOAD_ASKED_BYTES, "upload_asked is 40 bytes");
_Static_assert(offsetof(upload_asked, starts) == 0, "upload_asked.starts is at 0");
_Static_assert(offsetof(upload_asked, conn) == 8, "upload_asked.conn is at 8");
_Static_assert(offsetof(upload_asked, bytes) == 16, "upload_asked.bytes is at 16");
_Static_assert(offsetof(upload_asked, number) == 24, "upload_asked.number is at 24");
_Static_assert(offsetof(upload_asked, case_id) == 28, "upload_asked.case_id is at 28");
_Static_assert(offsetof(upload_asked, email_bytes) == 32, "upload_asked.email_bytes is at 32");
_Static_assert(offsetof(upload_asked, route) == 34, "upload_asked.route is at 34");
_Static_assert(offsetof(upload_asked, kind) == 35, "upload_asked.kind is at 35");
_Static_assert(offsetof(upload_asked, scope) == 36, "upload_asked.scope is at 36");
_Static_assert(offsetof(upload_asked, part) == 37, "upload_asked.part is at 37");
_Static_assert(offsetof(upload_asked, reserved) == 38, "upload_asked.reserved is at 38");

_Static_assert(sizeof(upload_part_put) == UPLOAD_PART_PUT_BYTES, "upload_part_put is 32 bytes");
_Static_assert(offsetof(upload_part_put, starts) == 0, "upload_part_put.starts is at 0");
_Static_assert(offsetof(upload_part_put, conn) == 8, "upload_part_put.conn is at 8");
_Static_assert(offsetof(upload_part_put, upload) == 16, "upload_part_put.upload is at 16");
_Static_assert(offsetof(upload_part_put, bytes) == 20, "upload_part_put.bytes is at 20");
_Static_assert(offsetof(upload_part_put, outcome) == 24, "upload_part_put.outcome is at 24");
_Static_assert(offsetof(upload_part_put, part) == 25, "upload_part_put.part is at 25");
_Static_assert(offsetof(upload_part_put, type) == 26, "upload_part_put.type is at 26");
_Static_assert(offsetof(upload_part_put, reserved) == 27, "upload_part_put.reserved is at 27");

_Static_assert(sizeof(upload_finished) == UPLOAD_FINISHED_BYTES, "upload_finished is 64 bytes");
_Static_assert(offsetof(upload_finished, starts) == 0, "upload_finished.starts is at 0");
_Static_assert(offsetof(upload_finished, conn) == 8, "upload_finished.conn is at 8");
_Static_assert(offsetof(upload_finished, bytes) == 16, "upload_finished.bytes is at 16");
_Static_assert(offsetof(upload_finished, upload) == 24, "upload_finished.upload is at 24");
_Static_assert(offsetof(upload_finished, outcome) == 28, "upload_finished.outcome is at 28");
_Static_assert(offsetof(upload_finished, parts) == 29, "upload_finished.parts is at 29");
_Static_assert(offsetof(upload_finished, type) == 30, "upload_finished.type is at 30");
_Static_assert(offsetof(upload_finished, reserved) == 31, "upload_finished.reserved is at 31");
_Static_assert(offsetof(upload_finished, hash) == 32, "upload_finished.hash is at 32");

_Static_assert(sizeof(upload_answer) == UPLOAD_ANSWER_BYTES, "upload_answer is 40 bytes");
_Static_assert(offsetof(upload_answer, starts) == 0, "upload_answer.starts is at 0");
_Static_assert(offsetof(upload_answer, conn) == 8, "upload_answer.conn is at 8");
_Static_assert(offsetof(upload_answer, bytes) == 16, "upload_answer.bytes is at 16");
_Static_assert(offsetof(upload_answer, upload) == 24, "upload_answer.upload is at 24");
_Static_assert(offsetof(upload_answer, media) == 28, "upload_answer.media is at 28");
_Static_assert(offsetof(upload_answer, status) == 32, "upload_answer.status is at 32");
_Static_assert(offsetof(upload_answer, parts) == 34, "upload_answer.parts is at 34");
_Static_assert(offsetof(upload_answer, reserved) == 35, "upload_answer.reserved is at 35");

_Static_assert(sizeof(upload_serve) == UPLOAD_SERVE_BYTES, "upload_serve is 32 bytes");
_Static_assert(offsetof(upload_serve, starts) == 0, "upload_serve.starts is at 0");
_Static_assert(offsetof(upload_serve, conn) == 8, "upload_serve.conn is at 8");
_Static_assert(offsetof(upload_serve, bytes) == 16, "upload_serve.bytes is at 16");
_Static_assert(offsetof(upload_serve, media) == 24, "upload_serve.media is at 24");
_Static_assert(offsetof(upload_serve, type) == 28, "upload_serve.type is at 28");
_Static_assert(offsetof(upload_serve, store) == 29, "upload_serve.store is at 29");
_Static_assert(offsetof(upload_serve, parts) == 30, "upload_serve.parts is at 30");
_Static_assert(offsetof(upload_serve, reserved) == 31, "upload_serve.reserved is at 31");

_Static_assert(sizeof(upload_sent) == UPLOAD_SENT_BYTES, "upload_sent is 32 bytes");
_Static_assert(offsetof(upload_sent, starts) == 0, "upload_sent.starts is at 0");
_Static_assert(offsetof(upload_sent, conn) == 8, "upload_sent.conn is at 8");
_Static_assert(offsetof(upload_sent, bytes) == 16, "upload_sent.bytes is at 16");
_Static_assert(offsetof(upload_sent, media) == 24, "upload_sent.media is at 24");
_Static_assert(offsetof(upload_sent, outcome) == 28, "upload_sent.outcome is at 28");
_Static_assert(offsetof(upload_sent, reserved) == 29, "upload_sent.reserved is at 29");

_Static_assert(sizeof(upload_revoked) == UPLOAD_REVOKED_BYTES, "upload_revoked is 16 bytes");
_Static_assert(offsetof(upload_revoked, starts) == 0, "upload_revoked.starts is at 0");
_Static_assert(offsetof(upload_revoked, conn) == 8, "upload_revoked.conn is at 8");

_Static_assert(sizeof(upload_sweep) == UPLOAD_SWEEP_BYTES, "upload_sweep is 8 bytes");
_Static_assert(offsetof(upload_sweep, starts) == 0, "upload_sweep.starts is at 0");

_Static_assert(sizeof(upload_article_asked) == UPLOAD_ARTICLE_ASKED_BYTES, "upload_article_asked is 32 bytes");
_Static_assert(offsetof(upload_article_asked, starts) == 0, "upload_article_asked.starts is at 0");
_Static_assert(offsetof(upload_article_asked, conn) == 8, "upload_article_asked.conn is at 8");
_Static_assert(offsetof(upload_article_asked, bytes) == 16, "upload_article_asked.bytes is at 16");
_Static_assert(offsetof(upload_article_asked, article) == 24, "upload_article_asked.article is at 24");
_Static_assert(offsetof(upload_article_asked, email_bytes) == 28, "upload_article_asked.email_bytes is at 28");
_Static_assert(offsetof(upload_article_asked, kind) == 30, "upload_article_asked.kind is at 30");
_Static_assert(offsetof(upload_article_asked, reserved) == 31, "upload_article_asked.reserved is at 31");

extern const ev_entry upload_asked_entry;
extern const ev_entry upload_part_put_entry;
extern const ev_entry upload_finished_entry;
extern const ev_entry upload_answer_entry;
extern const ev_entry upload_serve_entry;
extern const ev_entry upload_sent_entry;
extern const ev_entry upload_revoked_entry;
extern const ev_entry upload_sweep_entry;
extern const ev_entry upload_article_asked_entry;
extern const ev_catalog upload_library;

#endif
