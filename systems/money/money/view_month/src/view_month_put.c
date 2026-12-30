#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/money/money/view_month/src/view_month_part.h"

enum { VIEW_MONTH_LINK_BYTES = 40 };

static const int64_t view_month_cents_most = 9007199254740991;

void view_month_put_words(rows *builder, uint8_t key, const char *words) {
    rows_text(builder, key, core_str_from_cstr(words));
}

void view_month_put_cents(rows *builder, uint8_t key, int64_t cents) {
    if (cents < -view_month_cents_most || cents > view_month_cents_most) return;
    rows_cents(builder, key, cents);
}

void view_month_put_known(rows *builder, uint8_t key, bool known, int64_t cents) {
    if (known) view_month_put_cents(builder, key, cents);
}

void view_month_put_switch(rows *builder, uint8_t key, bool holds) {
    rows_unsigned(builder, key, holds ? 1u : 0u);
}

void view_month_put_link(rows *builder, const char *thing, const char *own, size_t length) {
    char link[VIEW_MONTH_LINK_BYTES];
    core_buf_t out;
    if (!core_buf_init(&out, link, sizeof link)) return;
    core_buf_put_str(&out, core_str_from_cstr(thing));
    core_buf_put(&out, own, length);
    rows_text(builder, VIEW_MONTH_KEY_TO, core_buf_str(&out));
}

static uint32_t view_month_stored_lines(const costs_book *book) {
    return book->n_lines < COSTS_LINES_CAP ? book->n_lines : COSTS_LINES_CAP;
}

void view_month_put_line_name(rows *builder, const costs_book *book, uint32_t line) {
    if (line == 0 || line > view_month_stored_lines(book)) return;
    const costs_line *said = &book->line[line - 1];
    uint16_t written = said->name_bytes < MONEY_COSTS_NAME_MAX ? said->name_bytes : MONEY_COSTS_NAME_MAX;
    rows_text(builder, VIEW_MONTH_KEY_NAME, (core_str_t){said->name, written});
}

uint8_t view_month_line_result(const costs_book *book, uint32_t line) {
    if (line == 0 || line > view_month_stored_lines(book)) return 0;
    return book->line[line - 1].result;
}
