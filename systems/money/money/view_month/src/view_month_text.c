#include <stdint.h>

#include "lib/view/face/face_words.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_month/src/view_month_part.h"

void view_month_open(view_month_line *line) {
    if (!core_buf_init(&line->out, line->place, sizeof line->place)) line->out = (core_buf_t){0};
}

void view_month_say(view_month_line *line, const char *words) {
    core_buf_put_str(&line->out, core_str_from_cstr(words));
}

void view_month_money(view_month_line *line, int64_t cents) {
    face_words words = {0};
    core_buf_put_str(&line->out, face_words_money(&words, cents));
}

void view_month_count(view_month_line *line, uint64_t count, const char *one, const char *many) {
    core_buf_put_u64(&line->out, count);
    view_month_say(line, " ");
    view_month_say(line, count == 1 ? one : many);
}

void view_month_put(rows *builder, uint8_t key, const view_month_line *line) {
    rows_text(builder, key, core_buf_str(&line->out));
}

void view_month_put_words(rows *builder, uint8_t key, const char *words) {
    rows_text(builder, key, core_str_from_cstr(words));
}

void view_month_put_row_words(rows *builder, uint8_t shape, const char *words) {
    rows_begin(builder, shape);
    view_month_put_words(builder, VIEW_MONTH_KEY_TEXT, words);
}

void view_month_put_money(rows *builder, uint8_t key, const char *before, int64_t cents) {
    view_month_line line;
    view_month_open(&line);
    view_month_say(&line, before);
    view_month_money(&line, cents);
    view_month_put(builder, key, &line);
}

void view_month_put_short_day(view_month_line *line, int32_t day) {
    char full[WORDS_LONG_DAY_BYTES];
    size_t length = words_long_day_text(day, full, sizeof full);
    size_t space = 0;
    if (length == 0) return;
    while (space < length && full[space] != ' ') space++;
    if (space < VIEW_MONTH_SHORT_WEEKDAY || space >= length) {
        core_buf_put(&line->out, full, length);
        return;
    }
    core_buf_put(&line->out, full, VIEW_MONTH_SHORT_WEEKDAY);
    core_buf_put(&line->out, full + space, length - space);
}

void view_month_say_long_day(view_month_line *line, int32_t day) {
    char full[WORDS_LONG_DAY_BYTES];
    size_t length = words_long_day_text(day, full, sizeof full);
    if (length > 0) core_buf_put(&line->out, full, length);
}

uint32_t view_month_nights(const costs_month *month) {
    return month->n_nights < COSTS_MONTH_NIGHTS_CAP ? month->n_nights : COSTS_MONTH_NIGHTS_CAP;
}

uint32_t view_month_rows(const costs_month *month) {
    return month->n_rows < COSTS_LINES_CAP ? month->n_rows : COSTS_LINES_CAP;
}

uint32_t view_month_belows(const costs_month *month) {
    return month->n_below < COSTS_LINES_CAP ? month->n_below : COSTS_LINES_CAP;
}

int64_t view_month_negated(int64_t cents) {
    if (cents == INT64_MIN) return INT64_MIN;
    return -cents;
}

static uint32_t view_month_stored_lines(const costs_book *book) {
    return book->n_lines < COSTS_LINES_CAP ? book->n_lines : COSTS_LINES_CAP;
}

core_str_t view_month_line_name(const costs_book *book, uint32_t line) {
    uint32_t stored = view_month_stored_lines(book);
    uint16_t written = 0;
    if (line == 0 || line > stored) return core_str_from_cstr("A cost without a name");
    written = book->line[line - 1].name_bytes;
    if (written > MONEY_COSTS_NAME_MAX) written = MONEY_COSTS_NAME_MAX;
    return (core_str_t){book->line[line - 1].name, written};
}

void view_month_put_line_name(rows *builder, const costs_book *book, uint32_t line) {
    rows_text(builder, VIEW_MONTH_KEY_NAME, view_month_line_name(book, line));
}

uint8_t view_month_line_result(const costs_book *book, uint32_t line) {
    uint32_t stored = view_month_stored_lines(book);
    if (line == 0 || line > stored) return 0;
    return book->line[line - 1].result;
}
