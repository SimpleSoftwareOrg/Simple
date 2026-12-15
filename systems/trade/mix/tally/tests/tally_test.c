#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/tally/tally.h"

static tally_state state;
static const uint16_t counted[TALLY_KINDS] = {
    TRADE_FOREIGN_POS_PUT_CATEGORY,
    TRADE_FOREIGN_POS_CATEGORIES_COMPLETE,
    TRADE_FOREIGN_POS_PULL_COMPLETE,
    TRADE_FOREIGN_STAFF_SHIFTS_ROW_SET,
    TRADE_FOREIGN_STAFF_SHIFTS_ROW_DROPPED,
    TRADE_FOREIGN_STAFF_SHIFTS_EVENT_FROZEN,
    TRADE_FOREIGN_CALENDAR_EVENT_SET,
    TRADE_FOREIGN_CALENDAR_EVENT_REMOVED,
    TRADE_FOREIGN_CALENDAR_EVENT_SERIES_SET,
    TRADE_FOREIGN_CALENDAR_EVENT_NAMED,
    TRADE_FOREIGN_NOTIFY_OPENED,
    TRADE_FOREIGN_NOTIFY_REJECTED,
    TRADE_FOREIGN_MONEY_SALES_NIGHT_FIGURES,
    TRADE_FOREIGN_INVOICES_READING_SET,
    TRADE_FOREIGN_INVOICES_CORRECTED,
};

static void fold(uint16_t kind) {
    const ev_selector *selector = &tally_module.selectors[0];
    static unsigned char payload[4096];
    ev_head head = {.len = sizeof payload, .kind = kind, .seq = 1};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&state, &head, payload);
    }
}

static void t_each_kind_counts_in_its_own_place(ctest_t *test) {
    memset(&state, 0, sizeof state);
    for (uint16_t index = 0; index < TALLY_KINDS; index++) {
        for (uint16_t time = 0; time <= index; time++) fold(counted[index]);
    }
    for (uint16_t index = 0; index < TALLY_KINDS; index++) CHECK_EQ_U64(test, state.saw.saw[index], index + 1u);
    fold(TRADE_FOREIGN_CALL_REQUEST_5);
    fold(TRADE_FOREIGN_MONEY_SALES_RECEIPT_SET);
    CHECK_EQ_U64(test, state.saw.saw[0], 1);
}

static void t_the_module_folds_fifteen_kinds_and_handles_none(ctest_t *test) {
    CHECK_EQ_STR(test, tally_module.name, "mix.tally");
    CHECK_EQ_U64(test, TALLY_KINDS, 15);
    CHECK_EQ_U64(test, tally_module.handler_count, 0);
    CHECK_EQ_U64(test, tally_module.selectors[0].fold_count, TALLY_KINDS);
    CHECK_EQ_STR(test, tally_module.selectors[0].name, "mix.tally");
    CHECK_EQ_U64(test, sizeof(tally_state), 64);
}

static void t_a_count_stops_at_the_top(ctest_t *test) {
    memset(&state, 0, sizeof state);
    state.saw.saw[TALLY_INVOICES_CORRECTED] = UINT32_MAX;
    fold(TRADE_FOREIGN_INVOICES_CORRECTED);
    CHECK_EQ_U64(test, state.saw.saw[TALLY_INVOICES_CORRECTED], UINT32_MAX);
}

CTEST_SUITE("tally",
            {"each_kind_counts_in_its_own_place", t_each_kind_counts_in_its_own_place},
            {"the_module_folds_fifteen_kinds_and_handles_none", t_the_module_folds_fifteen_kinds_and_handles_none},
            {"a_count_stops_at_the_top", t_a_count_stops_at_the_top})
