#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_month/view_month_sheet.h"

enum { VIEW_MONTH_NAMES = 12, VIEW_MONTH_YEAR_SIGNS = 4, VIEW_MONTH_TENS_AT = 5, VIEW_MONTH_TEN = 10 };

static const char *const view_month_names[VIEW_MONTH_NAMES] = {"January", "February", "March", "April", "May", "June",
                                                               "July", "August", "September", "October", "November", "December"};

static uint32_t view_month_digit(char sign) {
    return (uint32_t)(unsigned char)sign - (uint32_t)(unsigned char)'0';
}

size_t view_month_sheet_words(int32_t first, char *place, size_t capacity) {
    char month[WORDS_MONTH_BYTES];
    core_buf_t out;
    if (words_month_text(first, month, sizeof month) != WORDS_MONTH_BYTES || !core_buf_init(&out, place, capacity)) return 0;
    uint32_t number = view_month_digit(month[VIEW_MONTH_TENS_AT]) * VIEW_MONTH_TEN + view_month_digit(month[VIEW_MONTH_TENS_AT + 1]);
    if (number == 0 || number > VIEW_MONTH_NAMES) return 0;
    core_buf_put_str(&out, core_str_from_cstr(view_month_names[number - 1u]));
    core_buf_put_str(&out, core_str_from_cstr(" "));
    core_buf_put(&out, month, VIEW_MONTH_YEAR_SIGNS);
    return core_buf_overflow(&out) ? 0 : core_buf_len(&out);
}
