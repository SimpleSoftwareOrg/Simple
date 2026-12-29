#ifndef LIB_DS_TREEROWS_TREEROWS_H
#define LIB_DS_TREEROWS_TREEROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    TREEROWS_FILES = 65536,
    TREEROWS_CHANGES = 512,
    TREEROWS_PATH_MOST = 255,
    TREEROWS_PATH_ROOM = 256,
    TREEROWS_DIGEST_BYTES = 32,
    TREEROWS_ROW_BYTES = 48
};

typedef enum {
    TREEROWS_GONE = 0,
    TREEROWS_PLAIN,
    TREEROWS_EXECUTABLE,
    TREEROWS_LINK,
    TREEROWS_REPOSITORY
} treerows_mode;

typedef enum { TREEROWS_SET = 0, TREEROWS_BAD_PATH, TREEROWS_BAD_ROW, TREEROWS_FULL } treerows_answer;

typedef struct treerows_row {
    uint8_t content[TREEROWS_DIGEST_BYTES];
    uint64_t size;
    uint32_t path_at;
    uint8_t path_length;
    uint8_t mode;
    uint8_t zero[2];
} treerows_row;

_Static_assert(sizeof(treerows_row) == TREEROWS_ROW_BYTES, "a row is 48 bytes");

typedef struct treerows_base {
    const treerows_row *rows;
    const char *paths;
    uint32_t count;
    uint32_t path_bytes;
} treerows_base;

typedef struct treerows_overlay {
    uint32_t count;
    uint32_t zero;
    treerows_row rows[TREEROWS_CHANGES];
    char paths[TREEROWS_CHANGES * TREEROWS_PATH_ROOM];
} treerows_overlay;

typedef struct treerows_view {
    treerows_base base;
    const treerows_overlay *overlay;
} treerows_view;

typedef struct treerows_entry {
    core_str_t name;
    const treerows_row *row;
} treerows_entry;

typedef struct treerows_cursor {
    size_t length;
    char last[TREEROWS_PATH_ROOM];
} treerows_cursor;

typedef struct treerows_port {
    void *context;
    bool (*find)(void *context, core_str_t path, treerows_entry *entry);
    bool (*list)(void *context, core_str_t folder, treerows_cursor *cursor, treerows_entry *entry);
    bool (*bytes)(void *context, const treerows_row *row, core_str_t *bytes);
} treerows_port;

__attribute__((warn_unused_result)) bool treerows_path_ok(core_str_t path);
__attribute__((warn_unused_result)) bool treerows_base_sound(const treerows_base *base);
__attribute__((warn_unused_result)) bool treerows_view_sound(const treerows_view *view);
__attribute__((warn_unused_result)) treerows_answer treerows_set(treerows_overlay *overlay, core_str_t path, const treerows_row *row);

__attribute__((warn_unused_result)) bool treerows_find(const treerows_view *view, core_str_t path, treerows_entry *entry);
__attribute__((warn_unused_result)) bool treerows_list(const treerows_view *view, core_str_t folder, treerows_cursor *cursor, treerows_entry *entry);
__attribute__((warn_unused_result)) bool treerows_next(const treerows_view *view, treerows_cursor *cursor, treerows_entry *entry);
__attribute__((warn_unused_result)) bool treerows_digest(const treerows_view *view, uint8_t digest[TREEROWS_DIGEST_BYTES]);

#endif
