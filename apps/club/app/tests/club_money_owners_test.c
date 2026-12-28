#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/money/foreign/money_foreign.h"

static const char income[] = "\"action\":\"set_income\",\"date\":\"2026-03-14\",\"bar\":700,\"door\":280";

static bool count_owner_lists(void *context, const rawfile_record *rec) {
    uint32_t *count = context;
    if (rec->system == CLUB_MONEY + 1u && rec->head.kind == MONEY_FOREIGN_PEOPLE_OWNERS_SEEDED) *count += 1u;
    return true;
}

static uint32_t lists_at_money(void) {
    uint32_t count = 0;
    if (hostsim_records(&club_sim_host, count_owner_lists, &count) != RAWFILE_OK) return UINT32_MAX;
    return count;
}

static void t_the_list_reaches_money_and_holds_after_a_restart(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_NOTHING));
    CHECK(test, club_life_call("money", income));
    CHECK(test, strstr(club_life_reply(), "Set.") != NULL);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, lists_at_money(), 1);
    CHECK(test, club_sim_again());
    CHECK(test, club_life_call("money", income));
    CHECK(test, strstr(club_life_reply(), "Unchanged.") != NULL);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, lists_at_money(), 1);
}

CTEST_SUITE("club_money_owners",
            {"the_list_reaches_money_and_holds_after_a_restart", t_the_list_reaches_money_and_holds_after_a_restart})
