#include "lib/ds/reljudge/tests/reljudge_kit.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/reljudge/reljudge.h"

#define KIT_FIELD(type, member, form) {offsetof(type, member), sizeof(((type *)0)->member), form}

static const reljudge_field g_order[] = {
    KIT_FIELD(reljudge_kit_order, number, RELJUDGE_UNSIGNED),
    KIT_FIELD(reljudge_kit_order, price, RELJUDGE_SIGNED),
    KIT_FIELD(reljudge_kit_order, country, RELJUDGE_UNSIGNED),
    KIT_FIELD(reljudge_kit_order, padding, RELJUDGE_BYTES),
};

static const reljudge_field g_fee[] = {
    KIT_FIELD(reljudge_kit_fee, number, RELJUDGE_UNSIGNED), KIT_FIELD(reljudge_kit_fee, fee, RELJUDGE_SIGNED),
    KIT_FIELD(reljudge_kit_fee, price, RELJUDGE_SIGNED),    KIT_FIELD(reljudge_kit_fee, country, RELJUDGE_UNSIGNED),
    KIT_FIELD(reljudge_kit_fee, code, RELJUDGE_TEXT),       KIT_FIELD(reljudge_kit_fee, padding, RELJUDGE_BYTES),
};

static const reljudge_field g_letter[] = {
    KIT_FIELD(reljudge_kit_letter, customer, RELJUDGE_UNSIGNED),
    KIT_FIELD(reljudge_kit_letter, title_bytes, RELJUDGE_PART),
    KIT_FIELD(reljudge_kit_letter, body_bytes, RELJUDGE_PART),
};

static const reljudge_field g_pieces[] = {
    KIT_FIELD(reljudge_kit_pieces, count, RELJUDGE_UNSIGNED), KIT_FIELD(reljudge_kit_pieces, padding, RELJUDGE_BYTES),
    KIT_FIELD(reljudge_kit_piece, number, RELJUDGE_UNSIGNED), KIT_FIELD(reljudge_kit_piece, sort, RELJUDGE_UNSIGNED),
    KIT_FIELD(reljudge_kit_piece, spare, RELJUDGE_BYTES),     KIT_FIELD(reljudge_kit_piece, amount, RELJUDGE_SIGNED),
};

static const reljudge_kind g_kinds[] = {
    {.fields = g_order, .fixed_fields = 4, .fixed_bytes = sizeof(reljudge_kit_order), .kind = KIT_ORDER, .old_reads = true},
    {.fields = g_order, .fixed_fields = 4, .fixed_bytes = sizeof(reljudge_kit_order), .kind = KIT_QUOTE, .old_reads = true},
    {.fields = g_fee, .fixed_fields = KIT_FEE_FIELDS, .fixed_bytes = sizeof(reljudge_kit_fee), .kind = KIT_FEE, .old_reads = true},
    {.kind = KIT_WAIVED},
    {.kind = KIT_POINTS, .old_reads = true},
    {.fields = g_letter,
     .fixed_fields = KIT_LETTER_TEXT,
     .fixed_bytes = offsetof(reljudge_kit_letter, text),
     .tail = RELJUDGE_TEXT_TAIL,
     .kind = KIT_LETTER,
     .old_reads = true},
    {.fields = g_pieces,
     .fixed_fields = KIT_PIECE_NUMBER,
     .fixed_bytes = offsetof(reljudge_kit_pieces, pieces),
     .item_fields = 4,
     .item_bytes = sizeof(reljudge_kit_piece),
     .tail = RELJUDGE_LIST_TAIL,
     .kind = KIT_PIECES,
     .old_reads = true},
};

reljudge_kit_fee reljudge_kit_fee_of(uint16_t country, int64_t price, int64_t fee) {
    return (reljudge_kit_fee){.number = 7, .fee = fee, .price = price, .country = country, .code = "EUR"};
}

reljudge_record reljudge_kit_of_fee(const reljudge_kit_fee *fee) {
    return (reljudge_record){(const unsigned char *)fee, sizeof *fee, KIT_FEE};
}

reljudge_record reljudge_kit_of_order(const reljudge_kit_order *order) {
    return (reljudge_record){(const unsigned char *)order, sizeof *order, KIT_ORDER};
}

reljudge_record reljudge_kit_of_letter(const reljudge_kit_letter *letter) {
    uint32_t length = offsetof(reljudge_kit_letter, text);
    return (reljudge_record){(const unsigned char *)letter, length + letter->title_bytes + letter->body_bytes, KIT_LETTER};
}

reljudge_record reljudge_kit_of_pieces(const reljudge_kit_pieces *pieces) {
    uint32_t length = offsetof(reljudge_kit_pieces, pieces);
    uint32_t item = sizeof(reljudge_kit_piece);
    return (reljudge_record){(const unsigned char *)pieces, length + pieces->count * item, KIT_PIECES};
}

reljudge_record reljudge_kit_bare(uint16_t kind) {
    return (reljudge_record){.kind = kind};
}

reljudge_row reljudge_kit_change(uint16_t kind, uint32_t field) {
    return (reljudge_row){.rule = RELJUDGE_CHANGE, .kind = kind, .field = field};
}

reljudge_row reljudge_kit_french_fee(void) {
    reljudge_row row = reljudge_kit_change(KIT_FEE, KIT_FEE_FEE);
    row.range = RELJUDGE_SHARE;
    row.low = 40;
    row.high = 55;
    row.base.field = KIT_FEE_PRICE;
    row.where[0] = (reljudge_condition){.place = {.field = KIT_FEE_COUNTRY}, .equals = KIT_FRANCE};
    row.conditions = 1;
    return row;
}

reljudge_book reljudge_kit_book(const reljudge_row *rows, uint32_t count) {
    return (reljudge_book){.kinds = g_kinds, .rows = rows, .kind_count = sizeof g_kinds / sizeof g_kinds[0], .row_count = count};
}

reljudge_answer reljudge_kit_judge(const reljudge_row *row, reljudge_record before, reljudge_record after) {
    reljudge_book book = reljudge_kit_book(row, row != NULL);
    reljudge_step step = {.before = {&before, 1}, .after = {&after, 1}};
    return reljudge_judge(&book, &step);
}

reljudge_answer reljudge_kit_fees(const reljudge_row *row, const reljudge_kit_fee *before, const reljudge_kit_fee *after) {
    return reljudge_kit_judge(row, reljudge_kit_of_fee(before), reljudge_kit_of_fee(after));
}

void reljudge_kit_same(ctest_t *test, const reljudge_answer *answer) {
    reljudge_kit_is(test, answer, RELJUDGE_SAME, &(reljudge_difference){0});
    CHECK_EQ_U64(test, answer->shown, 0);
}

void reljudge_kit_is(ctest_t *test, const reljudge_answer *answer, reljudge_verdict verdict, const reljudge_difference *first) {
    CHECK_EQ_U64(test, answer->verdict, verdict);
    CHECK_EQ_U64(test, answer->first.reason, first->reason);
    CHECK_EQ_U64(test, answer->first.kind, first->kind);
    CHECK_EQ_U64(test, answer->first.field, first->field);
    CHECK_EQ_U64(test, answer->first.offset, first->offset);
    CHECK_EQ_U64(test, answer->first.before, first->before);
    CHECK_EQ_U64(test, answer->first.after, first->after);
    if (verdict == RELJUDGE_WRONG) CHECK_EQ_U64(test, answer->due | answer->shown, 0);
}
