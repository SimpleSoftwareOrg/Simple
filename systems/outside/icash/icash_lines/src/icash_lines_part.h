#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_LINES_SRC_ICASH_LINES_PART_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_LINES_SRC_ICASH_LINES_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/outside/icash/icash_text/icash_text.h"
#include "systems/outside/icash/icash_lines/icash_lines.h"

enum { LINES_STRING_BYTES = 64, LINES_JSON_DEPTH = 16 };

enum { LINES_TOP_MISSING = 0, LINES_TOP_ZERO = 1, LINES_TOP_ONE = 2, LINES_TOP_BAD = 3 };

typedef struct lines_reader {
    jpull_t pull;
    jpull_tok_t token;
    unsigned char strings[LINES_STRING_BYTES];
} lines_reader;

typedef struct lines_run {
    lines_reader reader;
    icash_lines_receipt *receipt;
    icash_lines_line line;
    int64_t quantity_micro;
    int64_t price_micro;
    uint8_t top_status;
    bool data_object;
    bool bad;
} lines_run;

__attribute__((warn_unused_result)) bool icash_lines_reader_open(lines_reader *reader, const unsigned char *body, uint32_t bytes);
__attribute__((warn_unused_result)) jpull_kind_t icash_lines_reader_next(lines_reader *reader);
__attribute__((warn_unused_result)) bool icash_lines_reader_skip(lines_reader *reader, jpull_kind_t first);
__attribute__((warn_unused_result)) uint8_t icash_lines_key_index(const lines_reader *reader, const char *const *keys, uint8_t count);
__attribute__((warn_unused_result)) bool icash_lines_scalar(const lines_reader *reader, jpull_kind_t kind, core_str_t *text);
__attribute__((warn_unused_result)) bool icash_lines_string(const lines_reader *reader, jpull_kind_t kind, core_str_t *text);
__attribute__((warn_unused_result)) bool icash_lines_take_key(uint32_t *seen, uint8_t key);

__attribute__((warn_unused_result)) bool icash_lines_text_is(core_str_t text, const char *literal);
__attribute__((warn_unused_result)) uint8_t icash_lines_digit(char byte);
__attribute__((warn_unused_result)) bool icash_lines_to_i32(int64_t value, int32_t *out);
__attribute__((warn_unused_result)) bool icash_lines_micro(core_str_t text, int64_t *micro);
__attribute__((warn_unused_result)) int64_t icash_lines_round(int64_t micro, int64_t micro_per_unit);
__attribute__((warn_unused_result)) bool icash_lines_product_cents(int64_t quantity_micro, int64_t price_micro, int64_t *cents);
__attribute__((warn_unused_result)) bool icash_lines_local_utc(core_str_t text, int64_t *utc);
__attribute__((warn_unused_result)) uint8_t icash_lines_status_of(core_str_t text);
__attribute__((warn_unused_result)) uint8_t icash_lines_kind_of(core_str_t text);

__attribute__((warn_unused_result)) bool icash_lines_receipt_object(lines_run *run);
__attribute__((warn_unused_result)) bool icash_lines_items(lines_run *run, jpull_kind_t kind);

#endif
