#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/system/tests/posting_stand_names.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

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

static uint32_t stand_row(ctest_t *test, const char *story) {
    const posting_view_facts facts = stand_facts();
    const posts_entry *entry = NULL;
    const post_step_row *row;
    post_stand stand;
    char name[WALK_HEX];
    char own[WALK_HEX];
    walk_name_post(name);
    for (uint32_t slot = 0; slot < POSTS_CAP && entry == NULL; slot++) {
        walk_hex(facts.posts->entries[slot].post_id, own);
        if (strcmp(own, name) == 0) entry = &facts.posts->entries[slot];
    }
    CHECK(test, entry != NULL);
    if (entry == NULL) return POST_STEP_ROWS;
    stand = posting_facts_stand(&facts, entry);
    row = post_step_of(&stand.facts);
    fprintf(stderr, "STAND %s", story);
    for (int at = 0; at < POST_STEP_ASKED; at++) fprintf(stderr, " %u", stand.facts.value[at]);
    fprintf(stderr, " row %u\n", row == NULL ? 0u : row->id);
    if (stand.record != NULL) {
        const publications_record *item = stand.record;
        const core_str_t told = publications_text(facts.pubs, item);
        fprintf(stderr, "RECORD %s rev=%u state=%u actor=%u seq=%llu call=%u attempt=%u http=%u outcome=%u reason=%u why=%.*s\n", story, item->revision, item->state, item->actor,
                (unsigned long long)item->call_seq, item->call, item->attempt, item->http_status, item->outcome, item->reason, (int)told.len, told.len ? told.ptr : "");
    }
    return row == NULL ? POST_STEP_ROW_NONE : row->id;
}

static void stand_every_name(ctest_t *test, const stand_names *names) {
    char story[WALK_STORY];
    int used = 0;
    for (const char *at = names->stories; sscanf(at, "%63s%n", story, &used) == 1; at += used) {
        CHECK(test, walk_play(test, story));
        walk_run();
        CHECK_EQ_U64(test, stand_row(test, story), names->row);
    }
}

static void trace_lines(const char *tag, const char *head) {
    for (const char *at = approval_kit_reply(); at != NULL && *at != 0; at = strchr(at, '\n') == NULL ? NULL : strchr(at, '\n') + 1)
        if (strncmp(at, head, strlen(head)) == 0) fprintf(stderr, "%s %.*s\n", tag, (int)strcspn(at, "\n"), at);
}

static void trace_now(ctest_t *test, const char *story) {
    fprintf(stderr, "PLAYED %s online=%u\n", story, walk_online());
    (void)stand_row(test, story);
    approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}");
    trace_lines("ALERT", "alert kind=");
    approval_kit_tool(test, POSTING_TOOL_WAITING, "{}");
    trace_lines("WAITING", "post ");
    trace_lines("WAITING", "pub ");
}

static void trace_steps(ctest_t *test, char *steps) {
    for (char *name = strtok(steps, ">"); name != NULL; name = strtok(NULL, ">")) {
        if (getenv("AT_ONCE") == NULL) walk_settle(test);
        const bool is_taken = name[1] == 0 ? walk_act(test, name[0]) : walk_take_named(test, name);
        fprintf(stderr, "TOOK %s %d %.400s\n", name, is_taken, approval_kit_reply());
        walk_settle(test);
        trace_now(test, name);
    }
}

static void trace_list(ctest_t *test, const char *path) {
    char line[256];
    FILE *list = fopen(path, "r");
    while (list != NULL && fscanf(list, "%255s", line) == 1) {
        char *steps = strchr(line, '>');
        if (steps != NULL) *steps++ = '\0';
        if (!walk_play(test, line)) continue;
        if (getenv("AT_ONCE") == NULL) walk_run();
        if (getenv("AT_ONCE") == NULL) trace_now(test, line);
        if (steps != NULL) trace_steps(test, steps);
        else {
            const walk_verdict *seen = walk_judge(test, line);
            for (uint32_t at = 0; at < seen->count; at++) fprintf(stderr, "JUDGE %s rule %u %.500s TRAIL %s\n", line, seen->found[at].rule, seen->found[at].words, seen->found[at].trail);
        }
    }
    if (list != NULL) fclose(list);
}

static void t_stand_every_story_meets_its_row(ctest_t *test) {
    if (getenv("STORIES") != NULL) { trace_list(test, getenv("STORIES")); return; }
    for (size_t index = 0; index < sizeof STAND_NAMES / sizeof STAND_NAMES[0]; index++) stand_every_name(test, &STAND_NAMES[index]);
}

CTEST_SUITE("posting_stand", {"every_story_meets_its_row", t_stand_every_story_meets_its_row})
