#include <stdlib.h>
#include <string.h>

#include "systems/front/shared/watchbook/tests/watchbook_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 4 };

static bool row_empty(const watchbook_row *row) {
    static const watchbook_row none = {0};
    return memcmp(row, &none, sizeof none) == 0;
}

static bool open_holds(const watchbook_state *book) {
    if (book->open_count > WATCHBOOK_OPEN) return false;
    for (uint32_t place = 0; place < WATCHBOOK_OPEN; place++) {
        const watchbook_row *row = &book->open[place];
        if (row_empty(row) != (place >= book->open_count)) return false;
        if (place < book->open_count && watchbook_find(book, row->rule, watchbook_subject(row)) != row) return false;
    }
    return true;
}

static bool past_holds(const watchbook_state *book) {
    if (book->past_count > WATCHBOOK_PAST) return false;
    for (uint32_t back = 0; back < WATCHBOOK_PAST; back++) {
        if (row_empty(&book->past[back]) != (back >= book->past_count)) return false;
    }
    return true;
}

static void fold_one(watchbook_state *book, const uint8_t *step, int64_t time_us) {
    static const char letters[] = "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz";
    const size_t length = step[1] % (sizeof letters);
    const notify_watch event = {.value = step[2], .limit = step[3] - 1, .rule = step[0] >> 4, .subject_bytes = length & UINT16_MAX,
                                .reserved = {step[3] == 9u}};
    const uint16_t kind = (step[0] & 1u) != 0u ? NOTIFY_WATCH_OVER : NOTIFY_WATCH_BEGAN;
    watchbook_kit_fold(book, &(ev_head){.kind = kind, .time_us = time_us}, &event, (core_str_t){letters, (step[0] & 2u) != 0u ? step[1] % 5u : length});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static watchbook_state book;
    memset(&book, 0, sizeof book);
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) {
        fold_one(&book, data + place, 1 + (int64_t)place);
        if (!open_holds(&book) || !past_holds(&book)) abort();
    }
    return 0;
}
