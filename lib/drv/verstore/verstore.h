#ifndef LIB_DRV_VERSTORE_VERSTORE_H
#define LIB_DRV_VERSTORE_VERSTORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/sha256/sha256.h"

enum { VERSTORE_VERSIONS = 128, VERSTORE_TABLE_BYTES = 28672, VERSTORE_REASON_BYTES = 96, VERSTORE_LINE_BYTES = 256 };

enum { VERSTORE_ROW_BYTES = 112, VERSTORE_LISTING = 16, VERSTORE_FILE_BYTES = 40960, VERSTORE_WORK_BYTES = 65536 };

typedef enum verstore_rc {
    VERSTORE_OK = 0,
    VERSTORE_REFUSED,
    VERSTORE_NOT_WHOLE,
    VERSTORE_NO_CURRENT,
    VERSTORE_TOO_LARGE,
    VERSTORE_ARGUMENT,
    VERSTORE_NO_ROOM,
    VERSTORE_FAILED,
    VERSTORE_NAMED,
    VERSTORE_ABSENT,
    VERSTORE_DAMAGED_TABLE,
    VERSTORE_DAMAGED_JOURNAL,
    VERSTORE_CLOSED
} verstore_rc;

typedef enum verstore_act {
    VERSTORE_ORDER = 1,
    VERSTORE_CHANGE,
    VERSTORE_BACK,
    VERSTORE_BAR,
    VERSTORE_FREEZE
} verstore_act;

typedef enum verstore_role { VERSTORE_LOOSE = 0, VERSTORE_CURRENT, VERSTORE_KEPT } verstore_role;

typedef enum verstore_state { VERSTORE_UNREAD = 0, VERSTORE_WHOLE, VERSTORE_DAMAGED, VERSTORE_MISSING } verstore_state;

typedef struct verstore_version {
    uint8_t digest[SHA256_BYTES];
    uint64_t bytes;
    verstore_role role;
    verstore_state state;
} verstore_version;

typedef struct verstore_table {
    core_str_t text;
    const verstore_version *versions;
    size_t count;
} verstore_table;

typedef struct verstore_note {
    uint64_t time_ms;
    uint64_t who;
    const uint8_t *digest;
    core_str_t reason;
    verstore_act act;
} verstore_note;

typedef struct verstore_book {
    uint64_t number;
    size_t count;
    size_t line_bytes;
    size_t text_bytes;
    size_t file_bytes;
    verstore_version versions[VERSTORE_VERSIONS];
    char line[VERSTORE_LINE_BYTES];
} verstore_book;

typedef struct verstore {
    ports_kfs_t files;
    uint64_t noted;
    bool ready;
    bool synced;
    bool tidy;
    bool unsettled;
    verstore_book book;
    verstore_book next;
    ports_kfs_dirent_t listing[VERSTORE_LISTING];
    char file[VERSTORE_FILE_BYTES];
    char work[VERSTORE_WORK_BYTES];
} verstore;

__attribute__((warn_unused_result)) verstore_rc verstore_open(verstore *store, ports_kfs_t files);
__attribute__((warn_unused_result)) core_str_t verstore_text(const verstore *store);
__attribute__((warn_unused_result)) bool verstore_line_waits(const verstore *store);

__attribute__((warn_unused_result)) verstore_rc verstore_put(verstore *store, const uint8_t digest[SHA256_BYTES], core_str_t bytes);
__attribute__((warn_unused_result)) verstore_state verstore_look(verstore *store, const uint8_t digest[SHA256_BYTES]);
__attribute__((warn_unused_result)) verstore_rc verstore_remove(verstore *store, const uint8_t digest[SHA256_BYTES]);

__attribute__((warn_unused_result)) verstore_rc verstore_change(verstore *store, const verstore_note *note, const verstore_table *table);
__attribute__((warn_unused_result)) verstore_rc verstore_refuse(verstore *store, const verstore_note *note);

__attribute__((warn_unused_result)) verstore_rc verstore_status(verstore *store, verstore_version *rows, size_t capacity, size_t *count);
__attribute__((warn_unused_result)) size_t verstore_row(char text[VERSTORE_ROW_BYTES], const verstore_version *row);

#endif
