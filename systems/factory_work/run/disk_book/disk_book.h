#ifndef SYSTEMS_FACTORY_WORK_RUN_DISK_BOOK_DISK_BOOK_H
#define SYSTEMS_FACTORY_WORK_RUN_DISK_BOOK_DISK_BOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/factory_work/run/catalog_records/run_disk_records.h"

enum {
    DISK_BOOK_ROOTS = 8,
    DISK_BOOK_ROWS = 256,
    DISK_BOOK_DUE_MAX = 32,
    DISK_BOOK_ROOT_BYTES = 136,
    DISK_BOOK_ROW_BYTES = 136,
    DISK_BOOK_DUE_BYTES = 16,
    DISK_BOOK_BYTES = 35920,
    DISK_BOOK_ROOT_RESERVED = 4,
    DISK_BOOK_DUE_RESERVED = 3
};

typedef struct disk_book_root {
    uint64_t free;
    uint64_t size;
    uint64_t floor;
    int64_t seen_us;
    uint64_t mark_free;
    int64_t mark_us;
    uint64_t next_free;
    int64_t next_us;
    uint16_t path_bytes;
    uint8_t state;
    uint8_t level;
    uint8_t reserved[DISK_BOOK_ROOT_RESERVED];
    char path[RUN_DISK_PATH_MAX];
} disk_book_root;

typedef struct disk_book_row {
    uint64_t number;
    uint64_t bytes;
    uint64_t rebuild_bytes;
    uint64_t entries;
    int64_t newest_us;
    uint64_t run_id;
    int64_t read_us;
    uint64_t base_bytes;
    int64_t base_us;
    uint32_t took_ms;
    uint16_t name_bytes;
    uint8_t root;
    uint8_t state;
    uint8_t label;
    uint8_t reason;
    uint8_t hidden;
    uint8_t cut;
    uint8_t changed;
    uint8_t base_state;
    uint8_t used;
    uint8_t reserved;
    char name[RUN_DISK_NAME_MAX];
} disk_book_row;

typedef struct disk_book {
    uint32_t used;
    uint32_t full;
    uint32_t odd;
    uint32_t reserved;
    disk_book_root roots[DISK_BOOK_ROOTS];
    disk_book_row rows[DISK_BOOK_ROWS];
} disk_book;

typedef struct disk_book_due_item {
    uint64_t number;
    uint32_t limit_s;
    uint8_t root;
    uint8_t reserved[DISK_BOOK_DUE_RESERVED];
} disk_book_due_item;

_Static_assert(sizeof(disk_book_root) == DISK_BOOK_ROOT_BYTES, "disk_book_root is 136 bytes");
_Static_assert(sizeof(disk_book_row) == DISK_BOOK_ROW_BYTES, "disk_book_row is 136 bytes");
_Static_assert(sizeof(disk_book_due_item) == DISK_BOOK_DUE_BYTES, "disk_book_due_item is 16 bytes");
_Static_assert(sizeof(disk_book) == DISK_BOOK_BYTES, "disk_book is 35920 bytes");
_Static_assert(offsetof(disk_book_root, path) == 72, "disk_book_root.path at 72");
_Static_assert(offsetof(disk_book_row, name) == 88, "disk_book_row.name at 88");
_Static_assert(offsetof(disk_book, roots) == 16, "disk_book.roots at 16");
_Static_assert(offsetof(disk_book, rows) == 1104, "disk_book.rows at 1104");

void disk_book_init(disk_book *book);
__attribute__((warn_unused_result)) const disk_book_row *disk_book_find(const disk_book *book, uint64_t number);

void disk_book_on_free(disk_book *book, const ev_head *head, ev_bytes payload);
void disk_book_on_size(disk_book *book, const ev_head *head, ev_bytes payload);
void disk_book_on_same(disk_book *book, const ev_head *head, ev_bytes payload);
void disk_book_take_free(disk_book *book, const ev_head *head, const run_disk_free *event, ev_bytes tail);
void disk_book_take_size(disk_book *book, const ev_head *head, const run_disk_size *event, ev_bytes tail);
void disk_book_take_same(disk_book *book, const ev_head *head, const run_disk_same *event, ev_bytes tail);

__attribute__((warn_unused_result)) bool disk_book_news(const disk_book_row *row, const run_disk_size *next);
__attribute__((warn_unused_result)) uint8_t disk_book_changed(const disk_book_row *row, uint64_t bytes, int64_t newest_us);
__attribute__((warn_unused_result)) bool disk_book_free_news(const disk_book_root *root, const run_disk_free *next, core_str_t path);

__attribute__((warn_unused_result)) bool disk_book_left_s(const disk_book_root *root, uint64_t free_bytes, int64_t now_us, uint64_t *left_out);
__attribute__((warn_unused_result)) uint8_t disk_book_level(const disk_book_root *root, uint64_t free_bytes, uint8_t state, int64_t now_us);

__attribute__((warn_unused_result)) uint32_t disk_book_due(const disk_book *book, int64_t now_us, disk_book_due_item *out, uint32_t cap);
__attribute__((warn_unused_result)) uint32_t disk_book_limit_s(uint32_t took_ms);
__attribute__((warn_unused_result)) uint64_t disk_book_growth(const disk_book_row *row);

#endif
