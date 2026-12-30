#include "lib/ds/checkrule/checkrule.h"

#include <stdbool.h>
#include <stdint.h>

checkrule_limits checkrule_usual(void) {
    static const checkrule_limits usual = {.record_days = 30,
                                           .start_share = 100,
                                           .drawn_runs = 300,
                                           .drawn_days = 30,
                                           .drawn_chance = 10000,
                                           .drawn_wait_ms = 1000,
                                           .looks = {300, 600, 1200},
                                           .look_every = 1200,
                                           .week_days = 7,
                                           .week_moves = 2,
                                           .trial_reds = 30,
                                           .trial_days = 30,
                                           .trial_false_share = 100,
                                           .trial_look_days = 60};
    return usual;
}

static uint32_t since(uint32_t now, uint32_t start) {
    return now > start ? now - start : 0;
}

static uint32_t days_seen(const checkrule_figures *figures, uint32_t today) {
    return figures->runs == 0 ? 0 : since(today, figures->first_day);
}

static bool share_allowed(const checkrule_limits *limits) {
    return limits->start_share > 0 && limits->start_share <= CHECKRULE_EVERY_EDIT;
}

static uint32_t share_of(checkrule_state state, const checkrule_limits *limits) {
    if (state == CHECKRULE_REMOVED) return 0;
    return state == CHECKRULE_DRAWN ? limits->start_share : CHECKRULE_EVERY_EDIT;
}

static uint64_t looks_until(uint32_t runs, const checkrule_limits *limits) {
    uint64_t passed = 0;
    for (uint32_t index = 0; index < CHECKRULE_LOOKS; index++) passed += runs >= limits->looks[index] ? 1u : 0u;
    if (limits->look_every == 0) return passed;
    return passed + since(runs, limits->looks[CHECKRULE_LOOKS - 1]) / limits->look_every;
}

static bool week_is_full(const checkrule_facts *facts, const checkrule_limits *limits) {
    uint32_t recent = 0;
    for (uint32_t index = 0; index < facts->move_count; index++) {
        recent += since(facts->today, facts->moves[index]) < limits->week_days ? 1u : 0u;
    }
    return recent >= limits->week_moves;
}

static checkrule_reason why_back(const checkrule_facts *facts, const checkrule_limits *limits) {
    if (facts->misses != 0) return CHECKRULE_MISSED;
    if (facts->reds_drawn != 0) return CHECKRULE_RED_DRAWN;
    if (facts->reds_before_good != 0) return CHECKRULE_RED_BEFORE_GOOD;
    if (facts->group != CHECKRULE_NO_GROUP) return CHECKRULE_PROTECTED;
    return share_allowed(limits) ? CHECKRULE_QUIET : CHECKRULE_SHARE_REFUSED;
}

static checkrule_reason why_not_yet(const checkrule_figures *figures, const checkrule_limits *limits) {
    uint32_t runs = since(figures->runs, figures->back_runs);
    uint32_t asked = since(figures->asked_runs, figures->back_runs);
    if (runs == 0 || runs < limits->drawn_runs) return CHECKRULE_FEW_RUNS;
    return looks_until(runs, limits) > looks_until(asked, limits) ? CHECKRULE_QUIET : CHECKRULE_NO_LOOK;
}

static bool waits_long(const checkrule_figures *figures, const checkrule_limits *limits) {
    return figures->wait_timed != 0 && figures->wait_ms / figures->wait_timed >= limits->drawn_wait_ms;
}

static checkrule_reason why_not_rare(const checkrule_figures *figures, const checkrule_facts *facts,
                                     const checkrule_limits *limits) {
    if (days_seen(figures, facts->today) < limits->drawn_days) return CHECKRULE_FEW_DAYS;
    if (figures->chance == 0 || figures->chance > limits->drawn_chance) return CHECKRULE_MAY_CATCH;
    if (!waits_long(figures, limits)) return CHECKRULE_SHORT_WAIT;
    return week_is_full(facts, limits) ? CHECKRULE_WEEK_FULL : CHECKRULE_QUIET;
}

static checkrule_reason why_not_drawn(const checkrule_figures *figures, const checkrule_facts *facts,
                                      const checkrule_limits *limits) {
    checkrule_reason reason = CHECKRULE_QUIET;
    if (facts->group != CHECKRULE_NO_GROUP) return CHECKRULE_PROTECTED;
    if (facts->stage != CHECKRULE_SWITCH) return CHECKRULE_NOT_THIS_STAGE;
    if (!share_allowed(limits)) return CHECKRULE_SHARE_REFUSED;
    reason = why_not_yet(figures, limits);
    return reason == CHECKRULE_QUIET ? why_not_rare(figures, facts, limits) : reason;
}

static bool few_false_alarms(const checkrule_figures *figures, const checkrule_limits *limits) {
    uint64_t wrong = (uint64_t)figures->false_alarms + figures->unsteady;
    uint64_t share = limits->trial_false_share < CHECKRULE_EVERY_EDIT ? limits->trial_false_share : CHECKRULE_EVERY_EDIT;
    return wrong * CHECKRULE_EVERY_EDIT <= (wrong + figures->catches) * share;
}

static checkrule_reason judge_trial(const checkrule_figures *figures, const checkrule_facts *facts,
                                    const checkrule_limits *limits) {
    uint64_t reds = (uint64_t)figures->catches + figures->false_alarms + figures->unsteady;
    uint32_t days = days_seen(figures, facts->today);
    bool ripe = reds >= limits->trial_reds || days >= limits->trial_days;
    if (ripe && few_false_alarms(figures, limits)) return CHECKRULE_TRIAL_PASSED;
    if (days >= limits->trial_look_days) return CHECKRULE_LOOK_AT_IT;
    return ripe ? CHECKRULE_TRIAL_NOISY : CHECKRULE_TRIAL_YOUNG;
}

static bool may_remove(const checkrule_facts *facts) {
    bool past_record = facts->stage > CHECKRULE_RECORD && facts->stage <= CHECKRULE_SWITCH;
    return past_record && facts->yes != 0 && facts->proof != 0;
}

static checkrule_answer answer(checkrule_state state, checkrule_reason reason, bool moves, const checkrule_limits *limits) {
    return (checkrule_answer){.state = state, .reason = reason, .share = share_of(state, limits), .moves = moves};
}

static checkrule_answer next_of_drawn(const checkrule_facts *facts, const checkrule_limits *limits) {
    checkrule_reason reason = why_back(facts, limits);
    if (reason != CHECKRULE_QUIET) return answer(CHECKRULE_ALWAYS, reason, true, limits);
    if (may_remove(facts)) return answer(CHECKRULE_REMOVED, CHECKRULE_YES_AND_PROOF, true, limits);
    return answer(CHECKRULE_DRAWN, reason, false, limits);
}

checkrule_answer checkrule_next(const checkrule_figures *figures, const checkrule_facts *facts, const checkrule_limits *limits) {
    bool trial = facts->state == CHECKRULE_TRIAL;
    checkrule_reason reason = CHECKRULE_GONE;
    if (facts->state == CHECKRULE_REMOVED) return answer(CHECKRULE_REMOVED, reason, false, limits);
    if (facts->state == CHECKRULE_DRAWN) return next_of_drawn(facts, limits);
    if (!trial && facts->state != CHECKRULE_ALWAYS) return answer(CHECKRULE_ALWAYS, CHECKRULE_STATE_UNKNOWN, true, limits);
    if (may_remove(facts)) return answer(CHECKRULE_REMOVED, CHECKRULE_YES_AND_PROOF, true, limits);
    reason = trial ? judge_trial(figures, facts, limits) : why_not_drawn(figures, facts, limits);
    if (reason == CHECKRULE_TRIAL_PASSED) return answer(CHECKRULE_ALWAYS, reason, true, limits);
    if (reason == CHECKRULE_QUIET) return answer(CHECKRULE_DRAWN, reason, true, limits);
    return answer(facts->state, reason, false, limits);
}

bool checkrule_stage_may_follow(checkrule_stage stage, checkrule_stage asked, uint32_t days, const checkrule_limits *limits) {
    if (stage == CHECKRULE_RECORD) return asked == CHECKRULE_REPAIR && days >= limits->record_days;
    if (stage == CHECKRULE_REPAIR) return asked == CHECKRULE_ADD;
    return stage == CHECKRULE_ADD && asked == CHECKRULE_SWITCH;
}
