#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/press/src/press_glue.h"

const clockwake_probe press_clock_probe = {
    .selector = "press.book", .wake_offset = offsetof(press_book, wake_s), .need = press_need_view};

static bool press_row_open(const press_row *row) {
    return row->born != 0u && row->outcome == 0u;
}

bool press_row_over(const press_book *book, const press_row *row, int64_t time_us) {
    if (!press_row_open(row) || time_us == INT64_MIN) return false;
    return clockwake_left(row->end_s, book->timeout_s, time_us) == 0u;
}

static clockwake_need press_need_until(const press_book *book, uint32_t end_s, int64_t time_us) {
    return clockwake_data(clockwake_left(end_s, book->timeout_s, time_us), time_us != INT64_MIN);
}

static clockwake_need press_need_rows(const press_book *book, uint32_t but, int64_t time_us, bool over_too) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    for (uint32_t index = 0; index < book->book_cap; index++) {
        const press_row *row = &book->rows[index];
        if (index == but || !press_row_open(row)) continue;
        if (!over_too && press_row_over(book, row, time_us)) continue;
        need = clockwake_least(need, press_need_until(book, row->end_s, time_us));
    }
    return need;
}

clockwake_need press_need(const press_book *book, int64_t time_us) {
    clockwake_need none = {.seconds = 0, .data_time = false};
    if (book == NULL || !press_book_configured(book)) return none;
    return press_need_rows(book, PRESS_BOOK_MAX, time_us, true);
}

clockwake_need press_need_view(const ev_view *view, int64_t time_us) {
    return press_need(press_read_book(view), time_us);
}

clockwake_need press_need_opened(const press_book *book, int64_t time_us) {
    uint32_t end_s = clockwake_end(time_us, book->timeout_s);
    return clockwake_least(press_need(book, time_us), press_need_until(book, end_s, time_us));
}

clockwake_need press_need_settled(const press_book *book, uint32_t slot, int64_t time_us) {
    return press_need_rows(book, slot, time_us, true);
}

clockwake_need press_need_ticked(const press_book *book, int64_t time_us) {
    return press_need_rows(book, PRESS_BOOK_MAX, time_us, false);
}
