#ifndef LIB_MOD_EXPORT_CATALOG_EXPORT_CATALOG_H
#define LIB_MOD_EXPORT_CATALOG_EXPORT_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    EXPORT_WRITE_BYTES = 24,
    EXPORT_WRITTEN_BYTES = 56,
    EXPORT_DROP_BYTES = 40
};

enum { EXPORT_HASH_BYTES = 32, EXPORT_BYTES_LIMIT = 1048576, EXPORT_WRITTEN_RESERVED = 3 };

enum {
    EXPORT_OK = 0,
    EXPORT_NO_CASE = 1,
    EXPORT_TOO_BIG = 2,
    EXPORT_FULL = 3,
    EXPORT_NO_ROOM = 4,
    EXPORT_DISK = 5
};

typedef struct export_write {
    uint64_t starts;
    uint64_t stream;
    uint32_t case_id;
    uint32_t editor;
} export_write;

typedef struct export_written {
    uint64_t starts;
    uint64_t stream;
    uint32_t bytes;
    uint8_t outcome;
    uint8_t reserved[EXPORT_WRITTEN_RESERVED];
    uint8_t hash[EXPORT_HASH_BYTES];
} export_written;

typedef struct export_drop {
    uint64_t starts;
    uint8_t hash[EXPORT_HASH_BYTES];
} export_drop;

_Static_assert(sizeof(export_write) == EXPORT_WRITE_BYTES, "export_write is 24 bytes");
_Static_assert(offsetof(export_write, starts) == 0, "export_write.starts is at 0");
_Static_assert(offsetof(export_write, stream) == 8, "export_write.stream is at 8");
_Static_assert(offsetof(export_write, case_id) == 16, "export_write.case_id is at 16");
_Static_assert(offsetof(export_write, editor) == 20, "export_write.editor is at 20");

_Static_assert(sizeof(export_written) == EXPORT_WRITTEN_BYTES, "export_written is 56 bytes");
_Static_assert(offsetof(export_written, starts) == 0, "export_written.starts is at 0");
_Static_assert(offsetof(export_written, stream) == 8, "export_written.stream is at 8");
_Static_assert(offsetof(export_written, bytes) == 16, "export_written.bytes is at 16");
_Static_assert(offsetof(export_written, outcome) == 20, "export_written.outcome is at 20");
_Static_assert(offsetof(export_written, reserved) == 21, "export_written.reserved is at 21");
_Static_assert(offsetof(export_written, hash) == 24, "export_written.hash is at 24");

_Static_assert(sizeof(export_drop) == EXPORT_DROP_BYTES, "export_drop is 40 bytes");
_Static_assert(offsetof(export_drop, starts) == 0, "export_drop.starts is at 0");
_Static_assert(offsetof(export_drop, hash) == 8, "export_drop.hash is at 8");

extern const ev_entry export_write_entry;
extern const ev_entry export_written_entry;
extern const ev_entry export_drop_entry;
extern const ev_catalog export_library;

#endif
