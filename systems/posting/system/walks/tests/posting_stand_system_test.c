#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/system/walks/tests/posting_stand_names.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static const void *stand_state(const char *selector) {
    const evplan *plan = &approval_kit_bench()->plan;
    uint32_t bytes = 0;
    return evplan_state(plan, 0, evplan_selector_named(plan, 0, selector), &bytes);
}

static posting_view_facts stand_facts(void) {
    const posting_bench *bench = approval_kit_bench();
    return (posting_view_facts){.posts = posting_bench_posts(bench),
                                .pubs = posting_bench_pubs(bench),
                                .drafting = posting_bench_drafting(bench),
                                .alerts = posting_bench_alerts(bench),
                                .marks = posting_bench_marks(bench),
                                .content = posting_bench_content(bench),
                                .follow = stand_state("editorial.pub_follow"),
                                .rules = posting_bench_rules(bench),
                                .week_batch = stand_state("editorial.week_batch"),
                                .schedule = posting_bench_schedule(bench),
                                .messages = posting_bench_view_messages(bench),
                                .owners = stand_state("editorial.setup_owners"),
                                .now_utc = POSTING_BENCH_START_UTC + bench->tick_at_s};
}

static const post_step_row *stand_step(ctest_t *test) {
    const posting_view_facts facts = stand_facts();
    const posts_entry *entry = NULL;
    post_stand stand;
    char name[WALK_HEX];
    char own[WALK_HEX];
    walk_name_post(name);
    for (uint32_t slot = 0; slot < POSTS_CAP && entry == NULL; slot++) {
        walk_hex(facts.posts->entries[slot].post_id, own);
        if (strcmp(own, name) == 0) entry = &facts.posts->entries[slot];
    }
    CHECK(test, entry != NULL);
    if (entry == NULL) return NULL;
    stand = posting_facts_stand(&facts, entry);
    return post_step_of(&stand.facts);
}

static uint32_t stand_row(ctest_t *test) {
    const post_step_row *row = stand_step(test);
    return row == NULL ? POST_STEP_ROW_NONE : row->number;
}

static void stand_every_name(ctest_t *test, const stand_names *names) {
    char story[WALK_STORY];
    int used = 0;
    for (const char *next = names->stories; sscanf(next, "%63s%n", story, &used) == 1; next += used) {
        CHECK(test, walk_play(test, story));
        walk_run();
        CHECK_EQ_U64(test, stand_row(test), names->row);
    }
}

static void t_stand_every_story_meets_its_row(ctest_t *test) {
    for (size_t index = 0; index < sizeof STAND_NAMES / sizeof STAND_NAMES[0]; index++) stand_every_name(test, &STAND_NAMES[index]);
}

static const char *stand_action_of(const post_step_row *row) {
    static const char *const ACTIONS[] = {[POST_STEP_DO_NOTHING] = "none", [POST_STEP_DO_WAIT] = "none",     [POST_STEP_DO_WITHDRAW] = "withdraw",
                                          [POST_STEP_DO_REJECT] = "reject", [POST_STEP_DO_EDIT] = "edit",     [POST_STEP_DO_APPROVE] = "approve",
                                          [POST_STEP_DO_SCHEDULE] = "schedule"};
    if (row == NULL || row->kind >= sizeof ACTIONS / sizeof ACTIONS[0]) return "?";
    return ACTIONS[row->kind] != NULL ? ACTIONS[row->kind] : "?";
}

static void t_stand_held_back_names_the_step_of_the_row(ctest_t *test) {
    static const char *const STORIES[] = {"lealeCa", "leayu", "nleayu"};
    char action[48];
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        const char *row;
        CHECK(test, walk_play(test, STORIES[index]));
        walk_run();
        (void)snprintf(action, sizeof action, " action=%s ", stand_action_of(stand_step(test)));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        row = strstr(approval_kit_reply(), "alert kind=held_back ");
        CHECK(test, row != NULL && strstr(row, action) != NULL);
    }
}

CTEST_SUITE("posting_stand", {"every_story_meets_its_row", t_stand_every_story_meets_its_row},
            {"held_back_names_the_step_of_the_row", t_stand_held_back_names_the_step_of_the_row})
