#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

void night_put_cells(rows *builder, const night_ctx *ctx, night_slot slot, const night_copy *cells, uint32_t count) {
    char digits[ROWS_DIGITS_BYTES];
    int64_t number = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (cells[index].number) {
            if (night_read_number(ctx, slot, cells[index].name, &number)) rows_signed_data(builder, cells[index].key, number);
            continue;
        }
        core_str_t text = night_read_cell(ctx, slot, cells[index].name, digits);
        if (text.len > 0) rows_text_masked(builder, cells[index].key, text, ROWS_MASK_SPACE);
    }
}

void night_put_night_link(rows *builder, uint8_t key, int64_t night) {
    char place[NIGHT_LINK_BYTES];
    char date[WORDS_DATE_BYTES];
    core_buf_t link;
    CORE_BUF_START(&link, place);
    core_buf_put_str(&link, core_str_from_cstr("night:"));
    core_buf_put_str(&link, (core_str_t){date, words_date_text(night, date, sizeof date)});
    rows_text_data(builder, key, core_buf_str(&link));
}

bool night_other_year(const night_ctx *ctx, int64_t day) {
    char year[WORDS_YEAR_BYTES];
    return words_other_year(day, eutime_local_day(ctx->now_utc, VENUE_CALENDAR_UTC_OFFSET_S), year, sizeof year) > 0;
}

void night_put_day(rows *builder, const night_ctx *ctx, int64_t night) {
    rows_signed_data(builder, NIGHT_KEY_NIGHT_DAY, night);
    night_put_switch(builder, NIGHT_KEY_OTHER_YEAR, night_other_year(ctx, night));
}

void night_put_switch(rows *builder, uint8_t key, bool holds) {
    rows_unsigned_data(builder, key, holds ? 1u : 0u);
}

void night_put_word(rows *builder, uint8_t key, const char *word) {
    rows_text_data(builder, key, core_str_from_cstr(word));
}
