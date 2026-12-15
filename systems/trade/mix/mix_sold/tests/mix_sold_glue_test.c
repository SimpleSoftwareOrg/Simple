#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/trade/mix/mix_sold/mix_sold.h"
#include "systems/trade/mix/mix_sold/src/mix_sold_part.h"

enum { NIGHT = 20462, MICROS = 1000000, TAIL_BYTES = 24 };

static mix_sold_book book;
static unsigned char payload[sizeof(mix_put_receipt_lines) + sizeof(mix_night_sold) + TAIL_BYTES];

static const ev_fold *fold_of(uint16_t kind) {
    const ev_selector *selector = &mix_sold_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static void fold_stored(uint16_t kind, const void *event, uint32_t fixed, int64_t time_s) {
    const ev_fold *fold = fold_of(kind);
    ev_head head = {.len = fixed + TAIL_BYTES, .kind = kind, .time_us = time_s * MICROS};
    memset(payload, 0xA5, sizeof payload);
    memcpy(payload, event, fixed);
    if (fold != NULL) fold->fold(&book, &head, payload);
}

static int64_t final_s(int32_t night) {
    return eutime_night_start_utc(night + 1, MIX_SALES_UTC_OFFSET_S);
}

static void t_stored_lines_with_a_tail_make_the_night_due(ctest_t *test) {
    mix_put_receipt_lines event = {.receipt = 7, .night = NIGHT, .parts = 1};
    mix_sold_pick pick = {0};
    int64_t now = final_s(NIGHT) - 7200;
    memset(&book, 0, sizeof book);
    CHECK(test, fold_of(MIX_PUT_RECEIPT_LINES) != NULL);
    fold_stored(MIX_PUT_RECEIPT_LINES, &event, sizeof event, now);
    CHECK(test, mix_sold_pick_due(&book, now, &pick));
    CHECK_EQ_I64(test, pick.night, NIGHT);
    CHECK_EQ_U64(test, pick.final, 0);
}

static void t_a_stored_night_sold_with_a_tail_is_counted_as_sent(ctest_t *test) {
    mix_put_receipt_lines lines = {.receipt = 7, .night = NIGHT, .parts = 1};
    mix_night_sold sold = {.night = NIGHT, .final = 0};
    mix_sold_pick pick = {0};
    int64_t now = final_s(NIGHT) - 7200;
    memset(&book, 0, sizeof book);
    CHECK(test, fold_of(MIX_NIGHT_SOLD) != NULL);
    fold_stored(MIX_PUT_RECEIPT_LINES, &lines, sizeof lines, now);
    fold_stored(MIX_NIGHT_SOLD, &sold, sizeof sold, now);
    CHECK_EQ_U64(test, book.sent, 1);
    CHECK(test, !mix_sold_pick_due(&book, now + 1, &pick));
}

CTEST_SUITE("mix_sold_glue",
            {"stored_lines_with_a_tail_make_the_night_due", t_stored_lines_with_a_tail_make_the_night_due},
            {"a_stored_night_sold_with_a_tail_is_counted_as_sent", t_a_stored_night_sold_with_a_tail_is_counted_as_sent})
