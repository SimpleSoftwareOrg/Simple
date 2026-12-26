#include "ctest/ctest.h"
#include "lib/sim/itemsim/tests/itemsim_kit.h"

static void t_a_fact_that_nobody_sends_is_found(ctest_t *test) {
    itemsim_fact_spec bad_specs[1] = {
        {ITEMSIM_FACT_ITEM_OPENED, "item.opened", "item", "", "itembook"},
    };
    CHECK_EQ_U64(test, itemsim_check_facts(bad_specs, 1), ITEMSIM_E_NO_SENDER);
}

static void t_a_fact_that_nobody_reads_is_found(ctest_t *test) {
    itemsim_fact_spec bad_specs[1] = {
        {ITEMSIM_FACT_ITEM_OPENED, "item.opened", "item", "item_intake", ""},
    };
    CHECK_EQ_U64(test, itemsim_check_facts(bad_specs, 1), ITEMSIM_E_NO_READER);
}

static const itemsim_fact_kind forgotten_facts[] = {
    ITEMSIM_FACT_ITEM_COUNTED,
    ITEMSIM_FACT_ITEM_HELD,
    ITEMSIM_FACT_ITEM_HOLD_ENDED,
    ITEMSIM_FACT_ASK_DECIDED,
    ITEMSIM_FACT_ASK_TAKEN_BACK,
    ITEMSIM_FACT_ITEM_CLOSED,
    ITEMSIM_FACT_RELEASE_ORDERED,
    ITEMSIM_FACT_ITEM_UNDONE,
    ITEMSIM_FACT_PAPER_MARKED,
};

static void t_all_catalog_facts_have_sender_and_reader(ctest_t *test) {
    size_t total = itemsim_fact_count();
    size_t need = sizeof forgotten_facts / sizeof forgotten_facts[0];
    const itemsim_fact_spec *specs = itemsim_fact_specs();
    CHECK(test, total >= 30);
    CHECK_EQ_U64(test, itemsim_check_facts(specs, total), ITEMSIM_OK);
    for (size_t index = 0; index < need; index++) {
        CHECK(test, itemsim_fact_spec_of(forgotten_facts[index]) != 0);
    }
}

static void t_unknown_fact_is_refused(ctest_t *test) {
    itemsim_fact bad = {.kind = ITEMSIM_FACT_NONE};
    itemsim_kit_reset();
    CHECK_EQ_U64(test, itemsim_kit_apply(&bad), ITEMSIM_E_BAD_FACT);
    CHECK_EQ_U64(test, itemsim_check_facts(0, 0), ITEMSIM_E_BAD_FACT);
}

CTEST_SUITE("itemsim_facts",
            {"a_fact_that_nobody_sends_is_found", t_a_fact_that_nobody_sends_is_found},
            {"a_fact_that_nobody_reads_is_found", t_a_fact_that_nobody_reads_is_found},
            {"all_catalog_facts_have_sender_and_reader", t_all_catalog_facts_have_sender_and_reader},
            {"unknown_fact_is_refused", t_unknown_fact_is_refused})
