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
    DWORDS_WHOLE_GIB = 1000,
    DWORDS_TROUBLE_KINDS = 3,
    DWORDS_RUNS_ROOT = 1,
    DWORDS_ASCII_MIN = 0x20,
    DWORDS_ASCII_MAX = 0x7E
};

typedef struct dwords_out {
    core_buf_t *text;
    size_t limit;
    char line[DWORDS_LINE_BYTES];
    core_buf_t buf;
} dwords_out;

typedef struct dwords_place_sum {
    uint64_t bytes;
    uint32_t listed;
    uint32_t unread;
    bool partial;
} dwords_place_sum;

typedef struct dwords_garbage_sum {
    uint64_t bytes;
    uint32_t count;
} dwords_garbage_sum;

void dwords_capital_at(core_buf_t *buf, size_t place);
__attribute__((warn_unused_result)) uint64_t dwords_age_s(int64_t now_us, int64_t then_us);
__attribute__((warn_unused_result)) bool dwords_has_any_active(const disk_book *book);
__attribute__((warn_unused_result)) bool dwords_names_a_run(const disk_book_row *row);

void dwords_put_cstr(core_buf_t *buf, const char *words);
void dwords_put_age(core_buf_t *buf, uint64_t age_sec);
void dwords_put_name(core_buf_t *buf, const char *raw, size_t len, uint8_t cut);
void dwords_put_count_word(core_buf_t *buf, uint64_t count, const char *one, const char *many);

void dwords_line_begin(dwords_out *out);
void dwords_line_flush(dwords_out *out);
__attribute__((warn_unused_result)) bool dwords_line_fits(const dwords_out *out, size_t extra);

#endif
