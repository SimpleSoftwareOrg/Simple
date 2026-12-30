#ifndef SYSTEMS_FACTORY_WORK_RUN_DISK_WORDS_DISK_WORDS_LINES_H
#define SYSTEMS_FACTORY_WORK_RUN_DISK_WORDS_DISK_WORDS_LINES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/factory_work/run/disk_words/disk_words.h"

enum {
    DISK_WORDS_WALK_LARGEST = 0,
    DISK_WORDS_WALK_GROWING = 1,
    DISK_WORDS_WALK_GARBAGE = 2,
    DISK_WORDS_WALK_UNREAD = 3
};

typedef struct disk_words_cursor {
    uint64_t value;
    uint64_t tie;
    uint32_t row_idx;
    uint8_t valid;
    uint8_t hidden;
    uint8_t reserved[2];
} disk_words_cursor;

__attribute__((warn_unused_result)) uint64_t disk_words_sat_add(uint64_t total, uint64_t more);
__attribute__((warn_unused_result)) uint64_t disk_words_growth(const disk_book_row *row);
__attribute__((warn_unused_result)) bool disk_words_root_active(const disk_book *book, uint8_t root);
__attribute__((warn_unused_result)) bool disk_words_row_active(const disk_book *book, const disk_book_row *row);

enum { DISK_WORDS_NO_TROUBLE = 0, DISK_WORDS_GETTING_LOW, DISK_WORDS_BELOW_LIMIT, DISK_WORDS_TROUBLES };

__attribute__((warn_unused_result)) uint8_t disk_words_trouble(const disk_book_root *info);
__attribute__((warn_unused_result)) bool disk_words_next_place(const disk_book *book, uint32_t *place, uint8_t *root);

void disk_words_capital(core_buf_t *buf);
void disk_words_put_size(core_buf_t *buf, uint64_t bytes);
void disk_words_put_place(core_buf_t *buf, const disk_book *book, uint8_t root);
void disk_words_put_watch(core_buf_t *buf, const disk_words_view *view);
void disk_words_put_place_line(core_buf_t *buf, const disk_words_view *view, uint8_t root);
void disk_words_put_total_tail(core_buf_t *buf, const disk_book *book, uint8_t root);
void disk_words_put_row_size(core_buf_t *buf, const disk_book_row *row);
void disk_words_put_row_where(core_buf_t *buf, const disk_words_view *view, const disk_book_row *row);
void disk_words_put_row_name(core_buf_t *buf, const disk_book_row *row);
void disk_words_put_garbage_head(core_buf_t *buf, uint32_t count, uint64_t bytes);
void disk_words_put_garbage_where(core_buf_t *buf, const disk_book *book, const disk_book_row *row);
void disk_words_put_more(core_buf_t *buf, uint32_t count, uint64_t bytes);

__attribute__((warn_unused_result)) bool disk_words_next_row(const disk_book *book, uint8_t kind, const disk_words_cursor *prev, disk_words_cursor *best);

#endif
