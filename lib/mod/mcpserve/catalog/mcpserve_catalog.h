#ifndef LIB_MOD_MCPSERVE_CATALOG_MCPSERVE_CATALOG_H
#define LIB_MOD_MCPSERVE_CATALOG_MCPSERVE_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { MCPSERVE_PENDING_BYTES = 40, MCPSERVE_RESUMED_BYTES = 16, MCPSERVE_PENDING_TAIL_MAX = 65464 };

enum {
    MCPSERVE_ID_MAX = 256, MCPSERVE_HEAD_PARTS_MAX = 3328, MCPSERVE_EMAIL_MAX = 254, MCPSERVE_FAMILY_MAX = 31,
    MCPSERVE_ACTION_MAX = 319, MCPSERVE_TOOL_MAX = 319
};

enum { MCPSERVE_SENT = 1, MCPSERVE_PARKED = 2, MCPSERVE_RESUMED_SENT = 1, MCPSERVE_RESUMED_REFUSED = 2 };

enum {
    MCPSERVE_CALLER_PERSON = 0,
    MCPSERVE_CALLER_READER = 1,
    MCPSERVE_CALLER_DESK = 2,
    MCPSERVE_CALLER_INBOX = 3,
    MCPSERVE_READER_MAX = MCPSERVE_CALLER_INBOX
};

enum { MCPSERVE_RESUMED_RESERVED_BYTES = 3 };

enum { MCPSERVE_KEPT_NOTE_BYTES = 48, MCPSERVE_KEPT_HASH_BYTES = 32, MCPSERVE_KEPT_RESERVED_BYTES = 3, MCPSERVE_KEPT_MAX = 1048576 };

enum { MCPSERVE_MENDED_NOTE_BYTES = 16, MCPSERVE_MENDED_MAX = 32768 };

enum { MCPSERVE_KEPT_SEEN = 1, MCPSERVE_KEPT_STREAMED = 2, MCPSERVE_KEPT_BY_BLOB = 3 };

typedef struct mcpserve_pending {
    uint64_t conn;
    int64_t due_us;
    uint16_t family;
    uint16_t action;
    uint16_t tool;
    uint8_t state;
    uint8_t reader;
    uint16_t id_bytes;
    uint16_t version_bytes;
    uint16_t method_bytes;
    uint16_t name_bytes;
    uint16_t email_bytes;
    uint8_t headers;
    uint8_t reserved;
    uint32_t args_bytes;
} mcpserve_pending;

typedef struct mcpserve_resumed {
    uint64_t conn;
    uint32_t person;
    uint8_t outcome;
    uint8_t reserved[MCPSERVE_RESUMED_RESERVED_BYTES];
} mcpserve_resumed;

typedef struct mcpserve_answer_kept {
    uint64_t conn;
    uint32_t bytes;
    uint8_t how;
    uint8_t reserved[MCPSERVE_KEPT_RESERVED_BYTES];
    uint8_t hash[MCPSERVE_KEPT_HASH_BYTES];
} mcpserve_answer_kept;

typedef struct mcpserve_answer_mended {
    uint64_t conn;
    uint32_t replaced;
    uint16_t family;
    uint16_t action;
} mcpserve_answer_mended;

_Static_assert(sizeof(mcpserve_pending) == MCPSERVE_PENDING_BYTES, "mcpserve_pending is 40 bytes");
_Static_assert(offsetof(mcpserve_pending, conn) == 0, "mcpserve_pending.conn is at 0");
_Static_assert(offsetof(mcpserve_pending, due_us) == 8, "mcpserve_pending.due_us is at 8");
_Static_assert(offsetof(mcpserve_pending, family) == 16, "mcpserve_pending.family is at 16");
_Static_assert(offsetof(mcpserve_pending, action) == 18, "mcpserve_pending.action is at 18");
_Static_assert(offsetof(mcpserve_pending, tool) == 20, "mcpserve_pending.tool is at 20");
_Static_assert(offsetof(mcpserve_pending, state) == 22, "mcpserve_pending.state is at 22");
_Static_assert(offsetof(mcpserve_pending, reader) == 23, "mcpserve_pending.reader is at 23");
_Static_assert(offsetof(mcpserve_pending, id_bytes) == 24, "mcpserve_pending.id_bytes is at 24");
_Static_assert(offsetof(mcpserve_pending, version_bytes) == 26, "mcpserve_pending.version_bytes is at 26");
_Static_assert(offsetof(mcpserve_pending, method_bytes) == 28, "mcpserve_pending.method_bytes is at 28");
_Static_assert(offsetof(mcpserve_pending, name_bytes) == 30, "mcpserve_pending.name_bytes is at 30");
_Static_assert(offsetof(mcpserve_pending, email_bytes) == 32, "mcpserve_pending.email_bytes is at 32");
_Static_assert(offsetof(mcpserve_pending, headers) == 34, "mcpserve_pending.headers is at 34");
_Static_assert(offsetof(mcpserve_pending, reserved) == 35, "mcpserve_pending.reserved is at 35");
_Static_assert(offsetof(mcpserve_pending, args_bytes) == 36, "mcpserve_pending.args_bytes is at 36");

_Static_assert(sizeof(mcpserve_resumed) == MCPSERVE_RESUMED_BYTES, "mcpserve_resumed is 16 bytes");
_Static_assert(offsetof(mcpserve_resumed, conn) == 0, "mcpserve_resumed.conn is at 0");
_Static_assert(offsetof(mcpserve_resumed, person) == 8, "mcpserve_resumed.person is at 8");
_Static_assert(offsetof(mcpserve_resumed, outcome) == 12, "mcpserve_resumed.outcome is at 12");
_Static_assert(offsetof(mcpserve_resumed, reserved) == 13, "mcpserve_resumed.reserved is at 13");
_Static_assert(sizeof(((mcpserve_resumed *)0)->reserved) == MCPSERVE_RESUMED_RESERVED_BYTES, "mcpserve_resumed.reserved is 3 bytes");

_Static_assert(sizeof(mcpserve_answer_kept) == MCPSERVE_KEPT_NOTE_BYTES, "mcpserve_answer_kept is 48 bytes");
_Static_assert(offsetof(mcpserve_answer_kept, conn) == 0, "mcpserve_answer_kept.conn is at 0");
_Static_assert(offsetof(mcpserve_answer_kept, bytes) == 8, "mcpserve_answer_kept.bytes is at 8");
_Static_assert(offsetof(mcpserve_answer_kept, how) == 12, "mcpserve_answer_kept.how is at 12");
_Static_assert(offsetof(mcpserve_answer_kept, reserved) == 13, "mcpserve_answer_kept.reserved is at 13");
_Static_assert(offsetof(mcpserve_answer_kept, hash) == 16, "mcpserve_answer_kept.hash is at 16");

_Static_assert(sizeof(mcpserve_answer_mended) == MCPSERVE_MENDED_NOTE_BYTES, "mcpserve_answer_mended is 16 bytes");
_Static_assert(offsetof(mcpserve_answer_mended, conn) == 0, "mcpserve_answer_mended.conn is at 0");
_Static_assert(offsetof(mcpserve_answer_mended, replaced) == 8, "mcpserve_answer_mended.replaced is at 8");
_Static_assert(offsetof(mcpserve_answer_mended, family) == 12, "mcpserve_answer_mended.family is at 12");
_Static_assert(offsetof(mcpserve_answer_mended, action) == 14, "mcpserve_answer_mended.action is at 14");

extern const ev_entry mcpserve_pending_entry;
extern const ev_entry mcpserve_resumed_entry;
extern const ev_entry mcpserve_answer_kept_entry;
extern const ev_entry mcpserve_answer_mended_entry;
extern const ev_catalog mcpserve_library;

#endif
