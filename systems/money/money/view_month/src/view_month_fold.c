#include <stdint.h>

#include "systems/money/money/view_month/src/view_month_part.h"

static int64_t view_month_cents(const view_month_amounts *amounts, uint32_t index) {
    const costs_month *month = amounts->month;
    return amounts->below ? month->below[amounts->chosen[index]].cents : month->row[amounts->chosen[index]].cents;
}

static bool view_month_known(const view_month_amounts *amounts, uint32_t index) {
    const costs_month *month = amounts->month;
    return amounts->below ? month->below[amounts->chosen[index]].known : month->row[amounts->chosen[index]].known;
}

static uint64_t view_month_size(int64_t cents) {
    return cents < 0 ? (uint64_t)0 - (uint64_t)cents : (uint64_t)cents;
}

static uint32_t view_month_larger(const view_month_amounts *amounts, uint32_t index) {
    uint64_t size = view_month_size(view_month_cents(amounts, index));
    uint32_t larger = 0;
    for (uint32_t other = 0; other < amounts->count; other++) {
        uint64_t beside = view_month_size(view_month_cents(amounts, other));
        if (other == index || !view_month_known(amounts, other)) continue;
        if (beside > size || (beside == size && other < index)) larger++;
    }
    return larger;
}

uint64_t view_month_folded(const view_month_amounts *amounts, uint32_t single) {
    uint32_t unknown = 0;
    uint32_t places = single - 1u;
    uint64_t folded = 0;
    if (amounts->count <= single) return 0;
    for (uint32_t index = 0; index < amounts->count; index++) unknown += view_month_known(amounts, index) ? 0u : 1u;
    uint32_t known_places = unknown < places ? places - unknown : 0u;
    uint32_t unknown_places = places;
    for (uint32_t index = 0; index < amounts->count; index++) {
        bool stays = view_month_known(amounts, index) ? view_month_larger(amounts, index) < known_places : unknown_places > 0;
        if (!view_month_known(amounts, index) && unknown_places > 0) unknown_places--;
        if (!stays) folded |= (uint64_t)1 << index;
    }
    return folded;
}

void view_month_sum_fold(const view_month_amounts *amounts, uint64_t folded, view_month_fold *fold) {
    *fold = (view_month_fold){0};
    for (uint32_t index = 0; index < amounts->count; index++) {
        if ((folded >> index & 1u) == 0) continue;
        fold->count++;
        if (!view_month_known(amounts, index)) fold->unknown++;
        else if (__builtin_add_overflow(fold->cents, view_month_cents(amounts, index), &fold->cents)) fold->cents = 0;
    }
}

void view_month_put_fold(rows *builder, const view_month_fold *fold, bool below) {
    view_month_line line;
    rows_begin(builder, below ? VIEW_MONTH_SHAPE_BELOW : VIEW_MONTH_SHAPE_LINE);
    view_month_open(&line);
    view_month_count(&line, fold->count, below ? "more investment" : "more cost", below ? "more investments" : "more costs");
    view_month_put(builder, VIEW_MONTH_KEY_NAME, &line);
    view_month_open(&line);
    if (fold->unknown > 0) view_month_count(&line, fold->unknown, "of them is not known yet", "of them are not known yet");
    else view_month_say(&line, "the smaller ones");
    view_month_put(builder, VIEW_MONTH_KEY_HOW, &line);
    view_month_put_money(builder, VIEW_MONTH_KEY_AMOUNT, "", fold->cents);
}
