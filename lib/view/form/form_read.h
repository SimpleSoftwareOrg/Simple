#ifndef LIB_VIEW_FORM_FORM_READ_H
#define LIB_VIEW_FORM_FORM_READ_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    FORM_SENTENCE_BYTES = 160,
    FORM_MONEY_PLACES = 2,
    FORM_DECIMAL_PLACES_MOST = 3,
    FORM_WHOLE_DIGITS_MOST = 12,
    FORM_CHOICES_MOST = 16,
    FORM_YEAR_FIRST = 2000,
    FORM_YEAR_LAST = 2099
};

typedef enum form_rc { FORM_READ = 0, FORM_EMPTY, FORM_FAULT } form_rc;

typedef struct form_sentence {
    char text[FORM_SENTENCE_BYTES];
} form_sentence;

typedef struct form_range {
    int64_t low;
    int64_t high;
    bool required;
    uint8_t reserved[7];
} form_range;

typedef struct form_decimal_rule {
    form_range thousandths;
    uint8_t places;
    uint8_t reserved[7];
} form_decimal_rule;

typedef struct form_moment_rule {
    int32_t base_offset_s;
    bool required;
    uint8_t reserved[3];
} form_moment_rule;

typedef struct form_wall {
    int32_t day;
    uint32_t minute;
} form_wall;

typedef struct form_words_rule {
    uint32_t byte_limit;
    bool lines_kept;
    bool required;
    uint8_t reserved[2];
} form_words_rule;

typedef struct form_choice_rule {
    const char *const *sent;
    uint8_t count;
    bool required;
    uint8_t reserved[6];
} form_choice_rule;

typedef struct form_picked {
    const core_str_t *items;
    uint8_t count;
    uint8_t reserved[7];
} form_picked;

__attribute__((warn_unused_result)) form_rc form_read_money(core_str_t typed, const form_range *cents_range, int64_t *cents, form_sentence *said);
__attribute__((warn_unused_result)) form_rc form_read_decimal(core_str_t typed, const form_decimal_rule *rule, int64_t *thousandths, form_sentence *said);
__attribute__((warn_unused_result)) form_rc form_read_number(core_str_t typed, const form_range *range, int64_t *number, form_sentence *said);
__attribute__((warn_unused_result)) bool form_money_show(int64_t cents, core_buf_t *shown);

__attribute__((warn_unused_result)) form_rc form_read_day(core_str_t typed, bool required, int32_t *day, form_sentence *said);
__attribute__((warn_unused_result)) form_rc form_read_clock(core_str_t typed, bool required, uint32_t *minute, form_sentence *said);
__attribute__((warn_unused_result)) form_rc form_moment_at(const form_wall *local, int32_t base_offset_s, int64_t *utc, form_sentence *said);
__attribute__((warn_unused_result)) form_rc form_read_moment(core_str_t typed, const form_moment_rule *rule, int64_t *utc, form_sentence *said);

__attribute__((warn_unused_result)) form_rc form_read_words(core_str_t typed, const form_words_rule *rule, core_buf_t *clean, form_sentence *said);

__attribute__((warn_unused_result)) form_rc form_read_choice(core_str_t typed, const form_choice_rule *rule, uint8_t *picked, form_sentence *said);
__attribute__((warn_unused_result)) form_rc form_read_choices(const form_picked *typed, const form_choice_rule *rule, uint32_t *mask, form_sentence *said);
__attribute__((warn_unused_result)) form_rc form_read_yes(core_str_t typed, bool *yes, form_sentence *said);

#endif
