#include "lib/view/spanrows/src/spanrows_internal.h"

enum { WORDS_THOUSAND = 1000, WORDS_SIXTY = 60, WORDS_HOUR = 3600, WORDS_TEN = 10, WORDS_HUNDREDTH_US = 10000, WORDS_HUNDRED = 100 };

static void words_put(core_buf_t *text, uint64_t number, const char *unit) {
    core_buf_put_u64(text, number);
    core_buf_put_str(text, core_str_from_cstr(unit));
}

static void words_seconds(uint64_t time_us, core_buf_t *text) {
    uint64_t hundredths = time_us / WORDS_HUNDREDTH_US % WORDS_HUNDRED;
    words_put(text, time_us / SPANROWS_MICROSECONDS_IN_SECOND, hundredths < WORDS_TEN ? ".0" : ".");
    words_put(text, hundredths, " s");
}

bool spanrows_time(uint64_t time_us, core_buf_t *text) {
    uint64_t seconds = time_us / SPANROWS_MICROSECONDS_IN_SECOND;
    if (time_us < WORDS_THOUSAND) {
        words_put(text, time_us, " \xC2\xB5s");
    } else if (seconds == 0) {
        words_put(text, time_us / WORDS_THOUSAND, " ms");
    } else if (seconds < WORDS_SIXTY) {
        words_seconds(time_us, text);
    } else if (seconds < WORDS_HOUR) {
        words_put(text, seconds / WORDS_SIXTY, " min ");
        words_put(text, seconds % WORDS_SIXTY, " s");
    } else {
        words_put(text, seconds / WORDS_HOUR, " h ");
        words_put(text, seconds / WORDS_SIXTY % WORDS_SIXTY, " min");
    }
    return !core_buf_overflow(text);
}

bool spanrows_words(const spanrows_row *row, core_buf_t *text) {
    if ((row->marks & SPANROWS_JOINED) == 0) {
        core_buf_put_str(text, row->name);
        return !core_buf_overflow(text);
    }
    words_put(text, row->spans, (row->marks & SPANROWS_LONG_TOO) != 0 ? " steps, " : " short steps, ");
    return spanrows_time(row->sum_us, text);
}
