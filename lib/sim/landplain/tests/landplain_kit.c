#include "lib/sim/landplain/tests/landplain_kit.h"

#include <string.h>

landworld_plan kit_plan;
landworld kit_world;
landscore kit_score;
landplain kit_plain;
static landplain_rule kit_rule;

void kit_three_changes(void) {
    static const uint16_t run_s[KIT_THREE] = {30, 20, 10};
    memset(&kit_plan, 0, sizeof kit_plan);
    kit_plan.config = (landworld_config){.seed = 7, .packages = KIT_THREE, .checks = KIT_THREE, .changes = KIT_THREE,
                                         .changes_an_hour = 1, .machines = 1, .build_fixed_s = KIT_FIXED_S};
    for (uint16_t each = 0; each < KIT_THREE; each++) {
        kit_plan.checks[each] = (landworld_check){.package = each, .run_s = run_s[each]};
        kit_plan.changes[each] = (landworld_change){.edits = 1ull << each, .check = each, .arrives_s = KIT_ARRIVES_S};
    }
}

bool kit_run(const landplain_rule *rule) {
    kit_rule = *rule;
    return landworld_start(&kit_world, &kit_plan) && landplain_run(&kit_plain, &kit_world, &kit_rule, &kit_score) && kit_world.now_s == kit_rule.ends_s;
}

void kit_check_fates(ctest_t *test, uint32_t landed, uint32_t sent_back, uint32_t wrongly_sent_back) {
    CHECK_EQ_U64(test, kit_score.landed, landed);
    CHECK_EQ_U64(test, kit_score.sent_back, sent_back);
    CHECK_EQ_U64(test, kit_score.wrongly_sent_back, wrongly_sent_back);
}

void kit_check_builds(ctest_t *test, uint32_t builds, uint64_t work_s) {
    CHECK_EQ_U64(test, kit_score.builds, builds);
    CHECK_EQ_U64(test, kit_score.build_work_s, work_s);
}

void kit_check_runs(ctest_t *test, uint32_t runs, uint64_t work_s) {
    CHECK_EQ_U64(test, kit_score.runs, runs);
    CHECK_EQ_U64(test, kit_score.run_work_s, work_s);
}

void kit_check_waits(ctest_t *test, uint32_t median_s, uint32_t longest_s) {
    CHECK_EQ_U64(test, kit_score.wait_median_s, median_s);
    CHECK_EQ_U64(test, kit_score.wait_longest_s, longest_s);
}

static uint32_t times_in_main(uint32_t change) {
    uint32_t times = 0;
    for (uint32_t place = 0; place < kit_world.main_count; place++) times += kit_world.main[place] == change ? 1u : 0;
    return times;
}

static bool is_fate_right(uint32_t change) {
    const landworld_change *row = &kit_plan.changes[change];
    uint32_t landed = times_in_main(change);
    uint32_t returned = kit_world.sent_back[change] ? 1u : 0;
    landscore_fate fate = kit_score.fates[change];
    if (landed != (fate == LANDSCORE_LANDED ? 1u : 0)) return false;
    if (returned != (fate == LANDSCORE_SENT_BACK || fate == LANDSCORE_WRONGLY_SENT_BACK ? 1u : 0)) return false;
    return landed + returned <= 1 && (landed + returned == 0 || row->arrives_s <= kit_world.now_s);
}

uint32_t kit_wrong_fates(uint32_t *arrived) {
    uint32_t wrong = 0;
    *arrived = 0;
    for (uint32_t change = 0; change < kit_plan.config.changes + kit_plan.added; change++) {
        if (kit_plan.changes[change].outside) continue;
        if (kit_plan.changes[change].arrives_s <= kit_world.now_s) (*arrived)++;
        if (!is_fate_right(change)) wrong++;
    }
    return wrong;
}
