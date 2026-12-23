#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/posting_ask_proposal.h"
#include "systems/posting/editorial/schedule/tests/schedule_choice_bench.h"

static const rules_cadence_set PROPOSAL_DAY_BEFORE = {.lead_s = 86400, .max_per_day = 1,
                                                  .channel = SCHEDULE_CHOICE_BENCH_CHANNEL, .pref_hour = 18};

static void proposal_open(ctest_t *test) {
    schedule_choice_bench_open();
    CHECK(test, schedule_choice_bench_rhythm(&PROPOSAL_DAY_BEFORE));
}

static posting_when_plan proposal_for(uint8_t state, int64_t now_utc) {
    static posts_state posts;
    static week_batch_state batch;
    static rules_state room;
    static uint8_t week_ids[POSTING_APPROVE_PERIOD_MAX][EDITORIAL_ID_BYTES];
    posting_ask_proposal_facts facts = {.rules = schedule_choice_bench_rules(), .posts = &posts,
                                        .pubs = schedule_choice_bench_pubs(), .schedule = schedule_choice_bench_schedule(),
                                        .week_batch = &batch, .room = &room, .week_ids = week_ids, .now_us = now_utc * 1000000};
    posts.entries[0] = *schedule_choice_bench_entry();
    posts.entries[0].state = state;
    posts.count = 1u;
    return posting_ask_proposal_of(&facts, &posts.entries[0]);
}

static void t_proposal_is_the_time_that_schedule_gives(ctest_t *test) {
    int64_t now_utc = schedule_choice_bench_utc(2026, 6, 10, 600u);
    posting_when_plan plan;
    proposal_open(test);
    schedule_choice_bench_set_now(now_utc);
    plan = proposal_for(EDITORIAL_POST_DRAFT, now_utc);
    CHECK_EQ_U64(test, plan.kind, POSTING_WHEN_PLAN_RHYTHM);
    CHECK_EQ_I64(test, plan.leaves.utc, schedule_choice_bench_choose(POSTING_WHEN_FORM_RHYTHM, "").due.utc);
    CHECK_EQ_U64(test, proposal_for(EDITORIAL_POST_STALE_STATE, now_utc).kind, POSTING_WHEN_PLAN_NONE);
    now_utc = schedule_choice_bench_utc(2026, 6, 11, 1600u);
    CHECK_EQ_U64(test, proposal_for(EDITORIAL_POST_DRAFT, now_utc).kind, POSTING_WHEN_PLAN_NO_TIME);
    schedule_choice_bench_open();
    CHECK_EQ_U64(test, proposal_for(EDITORIAL_POST_DRAFT, now_utc).kind, POSTING_WHEN_PLAN_NONE);
}

CTEST_SUITE("posting_ask_proposal", {"is_the_time_that_schedule_gives", t_proposal_is_the_time_that_schedule_gives})
