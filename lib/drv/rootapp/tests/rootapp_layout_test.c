#include "ctest/ctest.h"
#include "lib/drv/rootapp/tests/rootapp_layout.h"

enum { LAYOUT_CONTRACT = 1, LAYOUT_SHAPE = 20692, LAYOUT_PLACES = 537653 };

static uint32_t folded_places(void) {
    uint32_t folded = ROOTAPP_CONTRACT;
    for (size_t index = 0; index < sizeof rootapp_places / sizeof rootapp_places[0]; index++) {
        folded = (folded * ROOTAPP_FOLD + rootapp_places[index]) % ROOTAPP_PRIME;
    }
    return folded;
}

static void t_a_changed_layout_needs_a_new_contract_and_its_numbers_here(ctest_t *test) {
    CHECK_EQ_U64(test, ROOTAPP_CONTRACT, LAYOUT_CONTRACT);
    CHECK_EQ_U64(test, ROOTAPP_SHAPE, LAYOUT_SHAPE);
    CHECK_EQ_U64(test, folded_places(), LAYOUT_PLACES);
}

CTEST_SUITE("rootapp_layout",
            {"a_changed_layout_needs_a_new_contract_and_its_numbers_here", t_a_changed_layout_needs_a_new_contract_and_its_numbers_here})
