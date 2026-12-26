#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pickrule/pickrule.h"
#include "lib/ds/pickrule/tests/pickrule_kit.h"

enum { POINT = 10000, WHOLE = 1000000, CHANGES = 5 };

static pickrule_kit g_kit;

static void measured(pickrule_kit_place place, uint32_t goal_ppm, uint64_t forecast_ppm) {
    g_kit.accounts[place].goal_ppm = goal_ppm;
    g_kit.accounts[place].forecast_ppm = forecast_ppm;
    g_kit.accounts[place].forecast_known = true;
}

static void fill(void) {
    pickrule_kit_fill(&g_kit);
    measured(KIT_AT_OLDEST, WHOLE, 90 * POINT);
    measured(KIT_AT_NEWER, WHOLE, 40 * POINT);
    measured(KIT_AT_BEN, WHOLE, 0);
    measured(KIT_AT_SOUTH, WHOLE, 0);
}

static void proposes(ctest_t *test, uint64_t account, pickrule_proposes reason) {
    pickrule_proposal proposal = pickrule_propose(&g_kit.rows, KIT_ANA, KIT_NORTH);
    CHECK_EQ_U64(test, proposal.account, account);
    CHECK_EQ_U64(test, proposal.reason, reason);
}

static void the_most_room_is_proposed(ctest_t *test) {
    fill();
    proposes(test, KIT_ANA_NEWER, PICKRULE_PROPOSES_MOST_ROOM);
    measured(KIT_AT_NEWER, WHOLE / 2, 41 * POINT);
    proposes(test, KIT_ANA_OLDEST, PICKRULE_PROPOSES_MOST_ROOM);
    measured(KIT_AT_NEWER, WHOLE / 2, 40 * POINT);
    proposes(test, KIT_ANA_OLDEST, PICKRULE_PROPOSES_MOST_ROOM);
    measured(KIT_AT_NEWER, WHOLE / 2, 40 * POINT - 1);
    proposes(test, KIT_ANA_NEWER, PICKRULE_PROPOSES_MOST_ROOM);
}

static void a_forecast_above_the_goal_is_less_than_no_room(ctest_t *test) {
    fill();
    measured(KIT_AT_OLDEST, WHOLE, UINT64_MAX);
    measured(KIT_AT_NEWER, WHOLE, 150 * POINT);
    proposes(test, KIT_ANA_NEWER, PICKRULE_PROPOSES_MOST_ROOM);
}

static void a_proposal_changes_nothing(ctest_t *test) {
    fill();
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, KIT_ANA_OLDEST);
    proposes(test, KIT_ANA_NEWER, PICKRULE_PROPOSES_MOST_ROOM);
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, KIT_ANA_OLDEST);
    CHECK_EQ_U64(test, g_kit.answer.reason, PICKRULE_TOOK_OLDEST);
    pickrule_kit_bind(&g_kit, KIT_GOAL, KIT_ANA_NEWER);
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, KIT_ANA_NEWER);
}

static void one_account_is_no_choice(ctest_t *test) {
    fill();
    g_kit.accounts[KIT_AT_OLDEST].forecast_known = false;
    proposes(test, 0, PICKRULE_PROPOSES_NOTHING);
    fill();
    g_kit.accounts[KIT_AT_OLDEST].owner = KIT_BEN;
    pickrule_kit_lend(&g_kit, KIT_ANA, 0, INT64_MAX);
    proposes(test, 0, PICKRULE_PROPOSES_NOTHING);
    fill();
    g_kit.accounts[KIT_AT_OLDEST].vendor = KIT_SOUTH;
    proposes(test, 0, PICKRULE_PROPOSES_NOTHING);
    fill();
    g_kit.accounts[KIT_AT_OLDEST].number = 0;
    proposes(test, 0, PICKRULE_PROPOSES_NOTHING);
}

static void nobody_gets_no_proposal(ctest_t *test) {
    pickrule_proposal proposal;
    fill();
    g_kit.accounts[KIT_AT_OLDEST].owner = 0;
    g_kit.accounts[KIT_AT_NEWER].owner = 0;
    proposal = pickrule_propose(&g_kit.rows, 0, KIT_NORTH);
    CHECK_EQ_U64(test, proposal.account, 0);
    CHECK_EQ_U64(test, proposal.reason, PICKRULE_PROPOSES_NOTHING);
}

static void never_means_no_proposal(ctest_t *test) {
    static const bool may[CHANGES] = {true, false, true, true, false};
    fill();
    for (uint32_t change = 0; change < CHANGES; change++) {
        g_kit.vendors[0].change = (pickrule_change)change;
        proposes(test, may[change] ? KIT_ANA_NEWER : 0, may[change] ? PICKRULE_PROPOSES_MOST_ROOM : PICKRULE_PROPOSES_NEVER);
    }
}

CTEST_SUITE("pickrule_propose",
            {"the_most_room_is_proposed", the_most_room_is_proposed},
            {"a_forecast_above_the_goal_is_less_than_no_room", a_forecast_above_the_goal_is_less_than_no_room},
            {"a_proposal_changes_nothing", a_proposal_changes_nothing},
            {"one_account_is_no_choice", one_account_is_no_choice},
            {"nobody_gets_no_proposal", nobody_gets_no_proposal},
            {"never_means_no_proposal", never_means_no_proposal})
