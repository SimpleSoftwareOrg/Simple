#ifndef SYSTEMS_HOUSE_CASES_CASES_WORDS_CASES_WORDS_H
#define SYSTEMS_HOUSE_CASES_CASES_WORDS_CASES_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { CASES_WORDS_SHAPE_LINE = 1, CASES_WORDS_KEY_TEXT = 1, CASES_WORDS_KEY_NUMBER = 2, CASES_WORDS_UTC_OFFSET_S = 7200 };

enum {
    CASES_WORDS_STATUSES = 5,
    CASES_WORDS_PLACES = 3,
    CASES_WORDS_LEVELS = 3,
    CASES_WORDS_PAGE = 50,
    CASES_WORDS_OFFSET_MOST = 1024,
    CASES_WORDS_DAY_MIN = 10957,
    CASES_WORDS_DAY_MAX = 47481
};

typedef struct cases_words_text_rule {
    const char *name;
    const char *missing;
    const char *wrong;
    uint32_t least;
    uint32_t most;
    bool long_text;
} cases_words_text_rule;

typedef struct cases_words_choice {
    const char *name;
    const char *const *words;
    const char *wrong;
    uint8_t count;
    uint8_t first;
} cases_words_choice;

typedef struct cases_words_table {
    const char *label;
    const char *full;
    uint32_t used;
    uint32_t most;
} cases_words_table;

__attribute__((warn_unused_result)) args_rc cases_words_id(args_reader *reader, const char *name, bool required, uint32_t *value);
__attribute__((warn_unused_result)) args_rc cases_words_offset(args_reader *reader, uint32_t *value);
__attribute__((warn_unused_result)) args_rc cases_words_day(args_reader *reader, const char *name, int32_t *day);
__attribute__((warn_unused_result)) uint8_t cases_words_pick(args_reader *reader, const cases_words_choice *choice);
__attribute__((warn_unused_result)) args_rc cases_words_text(args_reader *reader, const cases_words_text_rule *rule, core_str_t *text);
__attribute__((warn_unused_result)) args_rc cases_words_flag(args_reader *reader, const char *name, bool *value);
__attribute__((warn_unused_result)) bool cases_words_text_holds(core_str_t text, bool long_text);
__attribute__((warn_unused_result)) int32_t cases_words_today(int64_t time_us);
__attribute__((warn_unused_result)) int32_t cases_words_tonight(int64_t time_us);
__attribute__((warn_unused_result)) uint32_t cases_words_year(int32_t day);

void cases_words_fill_line(rows *builder, const void *subject);
void cases_words_put_plain(rows *builder, core_str_t text);
void cases_words_put_name(rows *builder, const house_roles_book *roles, uint32_t person);
void cases_words_put_time(rows *builder, int64_t time_us);
void cases_words_put_day(rows *builder, int32_t day);
void cases_words_put_number(rows *builder, uint32_t number);
void cases_words_put_status(rows *builder, uint8_t status);
void cases_words_put_place(rows *builder, uint8_t place);
void cases_words_put_level(rows *builder, uint8_t level);
__attribute__((warn_unused_result)) bool cases_words_nearly_full(uint32_t used, uint32_t most);
void cases_words_put_table(rows *builder, const cases_words_table *table);

#endif
