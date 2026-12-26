#ifndef LIB_VIEW_BILLSUM_BILLSUM_H
#define LIB_VIEW_BILLSUM_BILLSUM_H

#include <stdint.h>

enum {
    BILLSUM_LINES = 64,
    BILLSUM_PIECES = 99,
    BILLSUM_PRICE_CENTS = 100000,
    BILLSUM_PERCENT = 99,
    BILLSUM_TURNOVER_CENTS = 1000000,
    BILLSUM_TIP_CENTS = 50000,
    BILLSUM_TIP_STEP_CENTS = 50,
    BILLSUM_TIP_RATES = 3,
    BILLSUM_RATE_PERCENT = 100,
    BILLSUM_NOTES = 2,
    BILLSUM_PARTS = 64
};

typedef enum billsum_reason {
    BILLSUM_SOLD = 0,
    BILLSUM_HOUSE,
    BILLSUM_STAFF,
    BILLSUM_PERFORMER,
    BILLSUM_SPILLED,
    BILLSUM_REASONS
} billsum_reason;

typedef enum billsum_answer {
    BILLSUM_FINE = 0,
    BILLSUM_BAD_PIECES,
    BILLSUM_BAD_PRICE,
    BILLSUM_BAD_PERCENT,
    BILLSUM_BAD_REASON,
    BILLSUM_FREE_HAS_PRICE,
    BILLSUM_ROUNDED_AWAY,
    BILLSUM_TOO_MANY_LINES,
    BILLSUM_TOO_MUCH,
    BILLSUM_BAD_TIP,
    BILLSUM_BAD_RATES,
    BILLSUM_BAD_AMOUNT,
    BILLSUM_TOO_LITTLE_GIVEN,
    BILLSUM_BAD_PARTS
} billsum_answer;

typedef struct billsum_line {
    int32_t price_cents;
    uint16_t pieces;
    uint8_t percent_off;
    uint8_t reason;
} billsum_line;

typedef struct billsum_total {
    int64_t listed_cents;
    int64_t discount_cents;
    int64_t turnover_cents;
    int64_t tip_cents;
    int64_t due_cents;
    uint32_t lines;
    uint32_t pieces[BILLSUM_REASONS];
} billsum_total;

typedef struct billsum_tips {
    uint32_t count;
    int64_t cents[BILLSUM_TIP_RATES];
} billsum_tips;

typedef struct billsum_notes {
    uint32_t count;
    int64_t cents[BILLSUM_NOTES];
} billsum_notes;

billsum_answer billsum_line_cents(const billsum_line *line, int64_t *cents);
billsum_answer billsum_add_line(billsum_total *total, const billsum_line *line);
billsum_answer billsum_set_tip(billsum_total *total, int64_t tip_cents);
billsum_answer billsum_suggest_tips(int64_t turnover_cents, const uint8_t rates[BILLSUM_TIP_RATES], billsum_tips *tips);
billsum_answer billsum_change(int64_t due_cents, int64_t given_cents, int64_t *change_cents);
billsum_notes billsum_notes_above(int64_t due_cents);
billsum_answer billsum_share(int64_t total_cents, uint32_t parts, uint32_t part, int64_t *cents);

#endif
