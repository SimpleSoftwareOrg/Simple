#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/ds/scorebook/tests/scorebook_kit.h"

enum { RECORD = 8, RECORDS_MOST = 256, PLACES = 3, HAPPENED = 10, MODELS = 4, ITEMS = 70, DAYS = 32, FIGURES = 5, LAST_DAY = 31, TRIAL_DAYS = 14 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void tell(const uint8_t *record) {
    scorebook_fact fact = scorebook_kit_fact(record[0] % HAPPENED, record[1] % MODELS, record[2] % ITEMS, record[3] % DAYS);
    scorebook_rc rc;
    fact.price = record[4];
    fact.share_ppm = record[4];
    if (fact.what == SCOREBOOK_READ) {
        fact.findings = record[5] % FIGURES;
        fact.right = record[6] % FIGURES;
        fact.missed = record[7] % FIGURES;
    }
    scorebook_kit_keep();
    rc = scorebook_kit_note(&fact);
    require(rc == SCOREBOOK_NOTED || scorebook_kit_same());
}

static void check_share(const scorebook_share *share) {
    const scorebook_range *range = &share->range;
    require(share->hits <= share->of && share->pieces <= SCOREBOOK_PIECES);
    require(share->enough == (share->pieces >= SCOREBOOK_ENOUGH && share->of >= SCOREBOOK_ENOUGH));
    if (share->enough) {
        require(range->low_ppm <= share->share_ppm && share->share_ppm <= range->high_ppm);
        require(range->high_ppm <= SCOREBOOK_WHOLE_PPM);
    } else {
        require(share->share_ppm == 0 && range->low_ppm == 0 && range->high_ppm == 0);
    }
}

static scorebook_difference mirror(scorebook_difference seen) {
    if (seen == SCOREBOOK_BETTER) return SCOREBOOK_WORSE;
    return seen == SCOREBOOK_WORSE ? SCOREBOOK_BETTER : seen;
}

static void check_measures(const scorebook_cell *cell, int64_t now_us) {
    for (scorebook_measure measure = SCOREBOOK_GREEN_AT_ONCE; measure <= SCOREBOOK_FAULTS_NAMED; measure++) {
        scorebook_share share = scorebook_look(cell, measure, now_us);
        check_share(&share);
        for (uint32_t place = 0; place < PLACES; place++) {
            const scorebook_cell *other = scorebook_kit_at(place);
            require(scorebook_compare(cell, other, measure, now_us) == mirror(scorebook_compare(other, cell, measure, now_us)));
        }
    }
}

static void check_ends(const scorebook_cell *cell, int64_t now_us) {
    scorebook_sums sums = scorebook_sum(cell, now_us);
    uint32_t not_accepted = 0;
    uint32_t old = 0;
    for (uint32_t slot = 0; slot < cell->count; slot++) {
        const scorebook_piece *piece = &cell->pieces[slot];
        bool has_ended = (piece->marks & (SCOREBOOK_MARK_LANDED | SCOREBOOK_MARK_GIVEN_UP)) != 0;
        not_accepted += scorebook_end_of(piece, now_us) == SCOREBOOK_IS_NOT_ACCEPTED ? 1u : 0u;
        old += has_ended && piece->ended_us < scorebook_kit_day(LAST_DAY - TRIAL_DAYS) ? 1u : 0u;
    }
    require(sums.pieces == cell->count && sums.open + sums.accepted + not_accepted == sums.pieces);
    require(scorebook_look(cell, SCOREBOOK_ACCEPTED, now_us).pieces == old);
}

static uint32_t sorted_prices(const scorebook_cell *cell, uint64_t *sorted) {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < cell->count; slot++) {
        uint64_t price = cell->pieces[slot].price;
        uint32_t place = count;
        if (price == 0) continue;
        for (; place > 0 && sorted[place - 1u] > price; place--) sorted[place] = sorted[place - 1u];
        sorted[place] = price;
        count++;
    }
    return count;
}

static void check_price(const scorebook_cell *cell) {
    static uint64_t sorted[SCOREBOOK_PIECES];
    uint32_t count = sorted_prices(cell, sorted);
    scorebook_price price = scorebook_kit_expect(&cell->key);
    require((price.from == SCOREBOOK_FROM_CELL) == (count >= SCOREBOOK_PRICES_ENOUGH));
    if (price.from == SCOREBOOK_FROM_CELL) require(price.price == sorted[count - count / 10u - 1u]);
    if (price.from == SCOREBOOK_FROM_JOB) require(count == 0 || price.price >= sorted[count - 1u]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    int64_t now_us = scorebook_kit_day(LAST_DAY);
    scorebook_kit_begin(PLACES);
    for (size_t record = 0; record < RECORDS_MOST && (record + 1) * RECORD <= size; record++) tell(data + record * RECORD);
    for (uint32_t place = 0; place < PLACES; place++) {
        const scorebook_cell *cell = scorebook_kit_at(place);
        check_measures(cell, now_us);
        check_ends(cell, now_us);
        check_price(cell);
    }
    require(scorebook_kit_outside_untouched());
    return 0;
}
