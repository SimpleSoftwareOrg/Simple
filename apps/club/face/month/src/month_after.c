#include "apps/club/face/month/src/month_internal.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"

enum { MONTH_AFTER_BYTES = 40 };

static core_str_t month_name_in(core_str_t long_day) {
    size_t start = long_day.len;
    while (start > 0 && long_day.ptr[start - 1u] != ' ') start -= 1u;
    return (core_str_t){.ptr = long_day.ptr + start, .len = long_day.len - start};
}

static void month_emit_after(rows *builder, int32_t chosen) {
    char long_day[WORDS_LONG_DAY_BYTES];
    char place[MONTH_AFTER_BYTES];
    core_buf_t words;
    size_t length = words_long_day_text(chosen, long_day, sizeof long_day);
    (void)core_buf_init(&words, place, sizeof place);
    core_buf_put_str(&words, core_str_from_cstr("After "));
    core_buf_put_str(&words, month_name_in((core_str_t){.ptr = long_day, .len = length}));
    rows_begin(builder, MONTH_SHAPE_AFTER);
    rows_text_data(builder, MONTH_KEY_ROW, core_str_from_cstr("after"));
    rows_text_data(builder, MONTH_KEY_TEXT, core_buf_str(&words));
}

static void month_emit_later(rows *builder, const rows_data *data, month_slot_info info, bool is_due) {
    char digits[ROWS_DIGITS_BYTES];
    char day[WORDS_DAY_BYTES];
    rows_place place = month_place_of(info);
    core_str_t event_id = rows_data_text(data, place, core_str_from_cstr("event"), digits);
    rows_begin(builder, MONTH_SHAPE_LATER);
    rows_text_data(builder, MONTH_KEY_ROW, event_id);
    rows_text_data(builder, MONTH_KEY_TEXT, rows_data_text(data, place, core_str_from_cstr("title_short"), digits));
    rows_text_data(builder, MONTH_KEY_DAY, (core_str_t){.ptr = day, .len = words_day_text(info.day, day, sizeof day)});
    rows_text_data(builder, MONTH_KEY_TIME, rows_data_text(data, place, core_str_from_cstr("end_words"), digits));
    rows_text_data(builder, MONTH_KEY_TO, rows_data_text(data, place, core_str_from_cstr("to"), digits));
    month_emit_later_miss(builder, is_due);
}

void month_emit_after_month(rows *builder, const month_list *coming, int32_t chosen, uint64_t due_bits) {
    int32_t next_month = eutime_month_next(eutime_month_first(chosen));
    uint32_t index = 0;
    while (index < coming->count && coming->items[index].day < next_month) index++;
    if (index == coming->count) return;
    month_emit_after(builder, chosen);
    for (; index < coming->count; index++) {
        month_emit_later(builder, coming->data, coming->items[index], month_due_is_marked(due_bits, index));
    }
}
