#ifndef SYSTEMS_FACTORY_WORK_RUN_DISK_WORDS_SRC_DISK_WORDS_INTERNAL_H
#define SYSTEMS_FACTORY_WORK_RUN_DISK_WORDS_SRC_DISK_WORDS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/factory_work/run/disk_words/disk_words.h"

enum {
    DWORDS_LINE_BYTES = 256,
    DWORDS_LARGEST_MAX = 15,
    DWORDS_GROWING_MAX = 5,
    DWORDS_ASCII_MIN = 0x20,
    DWORDS_ASCII_MAX = 0x7E
};

typedef struct dwords_out {
    core_buf_t *text;
    size_t limit;
    char line[DWORDS_LINE_BYTES];
    core_buf_t buf;
} dwords_out;

typedef struct dwords_cursor {
    uint64_t value;
    uint64_t number;
    uint32_t row_idx;
    uint8_t valid;
    uint8_t reserved[3];
} dwords_cursor;

typedef struct dwords_place_sum {
    uint64_t bytes;
    uint32_t listed;
    uint32_t unread;
    bool partial;
} dwords_place_sum;

uint64_t dwords_sat_add(uint64_t total, uint64_t more);
uint64_t dwords_age_s(int64_t now_us, int64_t then_us);
bool dwords_root_active(const disk_book *book, uint8_t root);
bool dwords_row_active(const disk_book *book, const disk_book_row *row);
bool dwords_has_any_active(const disk_book *book);

void dwords_put_cstr(core_buf_t *buf, const char *words);
void dwords_put_size(core_buf_t *buf, uint64_t bytes);
void dwords_put_age(core_buf_t *buf, uint64_t age_sec);
void dwords_put_name(core_buf_t *buf, const char *raw, size_t len, uint8_t cut);
void dwords_put_place(core_buf_t *buf, const disk_book *book, uint8_t root);
void dwords_put_row_name(core_buf_t *buf, const disk_book_row *row);
void dwords_put_count_word(core_buf_t *buf, uint64_t count, const char *one, const char *many);

void dwords_line_begin(dwords_out *out);
void dwords_line_flush(dwords_out *out);
bool dwords_line_fits(const dwords_out *out, size_t extra);

#endif
