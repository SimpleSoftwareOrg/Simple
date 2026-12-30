#ifndef SYSTEMS_POSTING_EDITORIAL_TEXT_DATES_SRC_TEXT_DATES_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_TEXT_DATES_SRC_TEXT_DATES_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/text_dates/text_dates.h"

enum {
    TEXT_DATES_YEAR_MIN = 1970,
    TEXT_DATES_YEAR_MAX = 2199,
    TEXT_DATES_ROW_MOST = 4,
    TEXT_DATES_DAY_MAX = 31,
    TEXT_DATES_HOUR_MAX = 12,
    TEXT_DATES_MAY = 5,
    TEXT_DATES_MONTH_MAX = 12,
    TEXT_DATES_YEAR_LETTER = 0x0433
};

enum {
    TEXT_DATES_DAY_DIGITS = 2,
    TEXT_DATES_MONTH_DIGITS = 2,
    TEXT_DATES_SHORT_YEAR_DIGITS = 2,
    TEXT_DATES_YEAR_DIGITS = 4
};

enum { TEXT_DATES_PHONE_MOST = 16, TEXT_DATES_MARKS_OUT_OF = 10 };

typedef enum text_dates_month_kind {
    TEXT_DATES_MONTH_FULL = 0,
    TEXT_DATES_MONTH_SHORT = 1,
    TEXT_DATES_MONTH_GERMAN = 2,
    TEXT_DATES_MONTH_GERMAN_SHORT = 3
} text_dates_month_kind;

typedef enum text_dates_year_status {
    TEXT_DATES_YEAR_NONE = 0,
    TEXT_DATES_YEAR_OK = 1,
    TEXT_DATES_YEAR_BAD = 2
} text_dates_year_status;

typedef struct text_dates_ctx {
    core_str_t text;
    int32_t near_day;
    int32_t near_year;
    size_t joined_at;
    text_dates_out *out;
} text_dates_ctx;

typedef struct text_dates_scan {
    size_t end;
    uint32_t value;
    uint32_t count;
} text_dates_scan;

typedef struct text_dates_piece {
    uint32_t day;
    uint32_t month;
    uint32_t year;
    uint8_t has_year;
    uint8_t is_short_month;
    uint8_t has_slash;
    uint8_t is_short_year;
} text_dates_piece;

typedef struct text_dates_token {
    size_t start;
    size_t end;
    uint32_t day;
    uint8_t reserved[4];
} text_dates_token;

typedef struct text_dates_pair {
    text_dates_token first;
    size_t second;
    size_t end;
    text_dates_piece piece;
    uint8_t has_dot;
    uint8_t has_slash;
    uint8_t reserved[6];
} text_dates_pair;

typedef struct text_dates_year_pick {
    size_t end;
    uint32_t year;
    uint8_t has_year;
    uint8_t reserved[3];
} text_dates_year_pick;

typedef struct text_dates_row {
    size_t start[TEXT_DATES_ROW_MOST];
    size_t token_end[TEXT_DATES_ROW_MOST];
    uint32_t days[TEXT_DATES_ROW_MOST];
    uint32_t count;
    uint8_t has_dot;
    uint8_t has_slash;
    uint8_t reserved[2];
} text_dates_row;

typedef struct text_dates_month {
    size_t start;
    size_t end;
    uint32_t month;
    uint8_t is_german;
    uint8_t reserved[3];
} text_dates_month;

typedef struct text_dates_month_row {
    const char *name;
    uint32_t first;
    uint16_t length;
    uint8_t month;
    uint8_t kind;
} text_dates_month_row;

__attribute__((warn_unused_result)) uint8_t text_dates_byte(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) uint8_t text_dates_u8(uint32_t value);
__attribute__((warn_unused_result)) bool text_dates_is_digit(uint8_t byte);
__attribute__((warn_unused_result)) bool text_dates_is_ascii_alpha(uint8_t byte);
__attribute__((warn_unused_result)) bool text_dates_point_is_digit(uint32_t point);
__attribute__((warn_unused_result)) bool text_dates_is_cyrillic_lead(uint8_t byte);
__attribute__((warn_unused_result)) bool text_dates_can_start_month(uint8_t byte);
__attribute__((warn_unused_result)) size_t text_dates_skip_space(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) bool text_dates_decode(text_dates_ctx *ctx, size_t pos, uint32_t *point, size_t *width);
__attribute__((warn_unused_result)) bool text_dates_decode_raw(core_str_t text, size_t pos, uint32_t *point, size_t *width);
__attribute__((warn_unused_result)) uint32_t text_dates_fold_point(uint32_t point);
__attribute__((warn_unused_result)) bool text_dates_is_letter_point(uint32_t point);
__attribute__((warn_unused_result)) bool text_dates_is_currency_point(uint32_t point);
__attribute__((warn_unused_result)) bool text_dates_left_ok(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) bool text_dates_right_ok(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) bool text_dates_year_right_ok(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) bool text_dates_match_prefix(text_dates_ctx *ctx, size_t pos, core_str_t word, size_t *end);
__attribute__((warn_unused_result)) bool text_dates_match_word(text_dates_ctx *ctx, size_t pos, const char *word, size_t *end);
__attribute__((warn_unused_result)) size_t text_dates_link_end(text_dates_ctx *ctx, size_t pos, uint8_t first);
__attribute__((warn_unused_result)) text_dates_scan text_dates_read_digits(text_dates_ctx *ctx, size_t pos, uint32_t limit);
__attribute__((warn_unused_result)) bool text_dates_num_ok(text_dates_ctx *ctx, const text_dates_scan *scan, uint32_t low, uint32_t high);
__attribute__((warn_unused_result)) bool text_dates_year_accept(const text_dates_scan *scan, uint32_t *year);
__attribute__((warn_unused_result)) bool text_dates_month_at(text_dates_ctx *ctx, size_t pos, text_dates_month *found);
__attribute__((warn_unused_result)) int32_t text_dates_clamp_near(int32_t near_day);
__attribute__((warn_unused_result)) int32_t text_dates_near_year(int32_t near_day);
__attribute__((warn_unused_result)) int32_t text_dates_nearest(text_dates_ctx *ctx, uint32_t month, uint32_t day);
__attribute__((warn_unused_result)) int32_t text_dates_piece_day(text_dates_ctx *ctx, const text_dates_piece *piece);
void text_dates_emit(text_dates_ctx *ctx, int32_t local_day, size_t start, size_t end);
__attribute__((warn_unused_result)) bool text_dates_refused_after(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) bool text_dates_behind_phone(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) bool text_dates_clock_half_after(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) bool text_dates_may_is_verb(text_dates_ctx *ctx, size_t day_start, const text_dates_month *month);
__attribute__((warn_unused_result)) size_t text_dates_joint(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) bool text_dates_date_follows(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) bool text_dates_numeric_follows(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) bool text_dates_word_follows(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) size_t text_dates_parse_day_token(text_dates_ctx *ctx, size_t pos, uint32_t *day);
__attribute__((warn_unused_result)) text_dates_year_status text_dates_parse_year(text_dates_ctx *ctx, size_t pos, uint32_t *year, size_t *end);
__attribute__((warn_unused_result)) bool text_dates_month_year(text_dates_ctx *ctx, size_t day_end, text_dates_year_pick *pick);
__attribute__((warn_unused_result)) bool text_dates_word_year(text_dates_ctx *ctx, size_t month_end, text_dates_year_pick *pick);
__attribute__((warn_unused_result)) size_t text_dates_try_numeric(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) size_t text_dates_try_pair(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) size_t text_dates_word_row(text_dates_ctx *ctx, size_t pos);
__attribute__((warn_unused_result)) size_t text_dates_month_first(text_dates_ctx *ctx, size_t pos);

#endif
