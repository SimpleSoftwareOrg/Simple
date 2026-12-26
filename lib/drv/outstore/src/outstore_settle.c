#include "lib/drv/outstore/src/outstore_parts.h"

static bool goes_on(outstore_rc said) {
    return said == OUTSTORE_OK || said == OUTSTORE_FULL || said == OUTSTORE_NO_ROOM;
}

static outstore_rc outstore_turn(outstore *store, const outstore_round *round, outstore_report *report, bool *more) {
    outstore_rc said = outstore_resolve_twice(store);
    if (said != OUTSTORE_OK) return said;
    outstore_count_rows(store);
    said = outstore_fill_book(store, round);
    if (said != OUTSTORE_OK) return said;
    said = outstore_carry_orders(store, round, report, more);
    if (said != OUTSTORE_OK) return said;
    said = outstore_drop_rows(store, report);
    if (said != OUTSTORE_OK) return said;
    if (!store->tight && !*more && outindex_count(store->config.index) + OUTSTORE_SPARE > OUTINDEX_KEYS) {
        store->tight = true;
        *more = true;
    }
    return OUTSTORE_OK;
}

static outstore_rc one_turn(outstore *store, const outstore_round *round, outstore_report *report, bool *more) {
    outstore_rc said = outstore_said(outindex_hold(store->config.index));
    *more = false;
    if (said != OUTSTORE_OK) return said;
    said = outstore_turn(store, round, report, more);
    outindex_release(store->config.index);
    report->turns++;
    return said;
}

static outstore_rc all_turns(outstore *store, const outstore_round *round, outstore_report *report) {
    outstore_rc said = OUTSTORE_OK;
    bool more = true;
    while (goes_on(said) && more) said = one_turn(store, round, report, &more);
    return goes_on(said) ? outstore_note(store, NULL, 0u) : said;
}

outstore_rc outstore_settle(outstore *store, const outstore_round *round, outstore_report *report) {
    if (store == NULL || round == NULL || report == NULL) return OUTSTORE_ARGUMENT;
    if (round->ended_count > 0u && round->ended == NULL) return OUTSTORE_ARGUMENT;
    outstore_rc said = outstore_note(store, NULL, 0u);
    *report = (outstore_report){0};
    store->tight = false;
    if (!goes_on(said)) return said;
    said = outstore_list(store, report);
    return said == OUTSTORE_OK ? all_turns(store, round, report) : said;
}
