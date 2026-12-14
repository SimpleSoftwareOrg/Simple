#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_tally/knowhow_tally.h"

static knowhow_tally_state state;
static const uint16_t counted[KNOWHOW_TALLY_KINDS] = {
    HOUSE_FOREIGN_NOTIFY_OPENED,
    HOUSE_FOREIGN_NOTIFY_REJECTED,
    HOUSE_FOREIGN_PEOPLE_ADDED,
    HOUSE_FOREIGN_PEOPLE_NAMED,
    HOUSE_FOREIGN_PEOPLE_EMAIL_SET,
    HOUSE_FOREIGN_PEOPLE_REMOVED,
    HOUSE_FOREIGN_PEOPLE_OWNERS_SEEDED,
    HOUSE_FOREIGN_CALENDAR_EVENT_SET,
    HOUSE_FOREIGN_CALENDAR_EVENT_NAMED,
    HOUSE_FOREIGN_CALENDAR_EVENT_SLUGGED,
    HOUSE_FOREIGN_CALENDAR_EVENT_REMOVED,
    HOUSE_FOREIGN_CALENDAR_SERIES_SET,
    HOUSE_FOREIGN_CALENDAR_EVENT_SERIES_SET,
    HOUSE_FOREIGN_CALENDAR_SERIES_REMOVED,
    HOUSE_FOREIGN_STAFF_CONTRACTS_ROLE_SET,
    KNOWHOW_IO_BLOB_STORED,
};

static void fold(uint16_t kind) {
    const ev_selector *selector = &knowhow_tally_module.selectors[0];
    static unsigned char payload[4096];
    ev_head head = {.len = sizeof payload, .kind = kind, .seq = 1};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&state, &head, payload);
    }
}

static void t_each_kind_counts_in_its_own_place(ctest_t *test) {
    memset(&state, 0, sizeof state);
    for (uint16_t index = 0; index < KNOWHOW_TALLY_KINDS; index++) {
        for (uint16_t time = 0; time <= index; time++) fold(counted[index]);
    }
    for (uint16_t index = 0; index < KNOWHOW_TALLY_KINDS; index++) CHECK_EQ_U64(test, state.saw.saw[index], index + 1u);
    fold(HOUSE_FOREIGN_CALL_REQUEST_6);
    fold(HOUSE_FOREIGN_ENDPOINTS_VERDICT);
    fold(KNOWHOW_ARTICLE_SET);
    CHECK_EQ_U64(test, state.saw.saw[0], 1);
}

static void t_the_module_folds_sixteen_kinds_and_handles_none(ctest_t *test) {
    const ev_selector *selector = &knowhow_tally_module.selectors[0];
    CHECK_EQ_STR(test, knowhow_tally_module.name, "knowhow.tally");
    CHECK_EQ_U64(test, KNOWHOW_TALLY_KINDS, 16);
    CHECK_EQ_U64(test, knowhow_tally_module.handler_count, 0);
    CHECK_EQ_U64(test, knowhow_tally_module.selector_count, 1);
    CHECK_EQ_U64(test, selector->fold_count, KNOWHOW_TALLY_KINDS);
    CHECK_EQ_STR(test, selector->name, "knowhow.tally");
    CHECK_EQ_U64(test, sizeof(knowhow_tally_state), 64);
    for (uint16_t index = 0; index < KNOWHOW_TALLY_KINDS; index++) CHECK_EQ_U64(test, selector->folds[index].kind, counted[index]);
}

static void t_a_count_stops_at_the_top(ctest_t *test) {
    memset(&state, 0, sizeof state);
    state.saw.saw[KNOWHOW_TALLY_BLOB_STORED] = UINT32_MAX;
    fold(KNOWHOW_IO_BLOB_STORED);
    CHECK_EQ_U64(test, state.saw.saw[KNOWHOW_TALLY_BLOB_STORED], UINT32_MAX);
}

CTEST_SUITE("knowhow_tally",
            {"each_kind_counts_in_its_own_place", t_each_kind_counts_in_its_own_place},
            {"the_module_folds_sixteen_kinds_and_handles_none", t_the_module_folds_sixteen_kinds_and_handles_none},
            {"a_count_stops_at_the_top", t_a_count_stops_at_the_top})
