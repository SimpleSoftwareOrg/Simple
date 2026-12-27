#include <stdint.h>

#include "lib/view/face/face_words.h"
#include "lib/view/words/words.h"
#include "systems/money/money/night_sheet/src/night_sheet_part.h"

bool night_sheet_night_known(int32_t night) {
    return night >= NIGHT_SHEET_NIGHT_MIN && night <= NIGHT_SHEET_NIGHT_MAX;
}

int64_t night_sheet_add(int64_t left, int64_t right) {
    int64_t sum = 0;
    if (__builtin_add_overflow(left, right, &sum)) return right > 0 ? INT64_MAX : INT64_MIN;
    return sum;
}

int64_t night_sheet_subtract(int64_t left, int64_t right) {
    int64_t rest = 0;
    if (__builtin_sub_overflow(left, right, &rest)) return right < 0 ? INT64_MAX : INT64_MIN;
    return rest;
}

int64_t night_sheet_income_of(const money_sales_shared_night *record) {
    return night_sheet_add(night_sheet_add(record->bar_cents, record->door_cents), record->other_reg_cents);
}

const money_sales_shared_night *night_sheet_record(const money_sales_shared_sales *sales, int32_t night) {
    const money_sales_shared_night *stored = money_sales_shared_night_of(sales, night);
    return stored != NULL && stored->source != MONEY_SOURCE_NONE ? stored : NULL;
}

void night_sheet_line_open(night_sheet_line *line) {
    (void)core_buf_init(&line->out, line->place, sizeof line->place);
}

void night_sheet_line_words(night_sheet_line *line, const char *words) {
    core_buf_put_str(&line->out, core_str_from_cstr(words));
}

void night_sheet_line_count(night_sheet_line *line, uint64_t count) {
    core_buf_put_u64(&line->out, count);
}

void night_sheet_line_money(night_sheet_line *line, int64_t cents) {
    face_words words = {.base_offset_s = MONEY_VENUE_UTC_OFFSET_S};
    core_buf_put_str(&line->out, face_words_money(&words, cents));
}

void night_sheet_line_put(rows *builder, uint8_t key, const night_sheet_line *line) {
    rows_text(builder, key, core_buf_str(&line->out));
}

void night_sheet_put_words(rows *builder, uint8_t key, const char *words) {
    rows_text(builder, key, core_str_from_cstr(words));
}

void night_sheet_put_row(rows *builder, const night_sheet_read *read) {
    char date[WORDS_DATE_BYTES];
    char day[WORDS_DAY_BYTES];
    rows_begin(builder, NIGHT_SHEET_ROW_NIGHT);
    rows_text(builder, NIGHT_SHEET_KEY_ID, (core_str_t){date, words_date_text(read->night, date, sizeof date)});
    rows_text(builder, NIGHT_SHEET_KEY_DAY, (core_str_t){day, words_day_text(read->night, day, sizeof day)});
}

void night_sheet_put_note(rows *builder, const char *words) {
    rows_begin(builder, NIGHT_SHEET_ROW_NOTE);
    night_sheet_put_words(builder, NIGHT_SHEET_KEY_TEXT, words);
}

void night_sheet_put_named(rows *builder, uint16_t shape, const char *name, int64_t cents) {
    rows_begin(builder, shape);
    night_sheet_put_words(builder, NIGHT_SHEET_KEY_NAME, name);
    rows_cents(builder, NIGHT_SHEET_KEY_AMOUNT, cents);
}
