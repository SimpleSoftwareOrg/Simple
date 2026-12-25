#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_switch.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

enum { BACK_CHANNEL = 3, BACK_NOW = 1797000000, BACK_AHEAD = BACK_NOW + 3600 };

static posts_state back_posts;
static rules_state back_rules;
static week_batch_state back_week;
static posting_content_state back_content;
static schedule_state back_schedule;
static char back_text[8192];

static const posting_setup_facts BACK_FROM = {.posts = &back_posts, .rules = &back_rules, .week_batch = &back_week,
                                              .content = &back_content, .schedule = &back_schedule};
static const posting_setup_switch BACK_FACTS = {.from = &BACK_FROM, .now_us = (int64_t)BACK_NOW * 1000000, .channel = BACK_CHANNEL};

static void back_clear(void) {
    memset(&back_posts, 0, sizeof back_posts);
    memset(&back_content, 0, sizeof back_content);
    rules_state_init(&back_rules);
    week_batch_init(&back_week);
    schedule_init(&back_schedule);
}

static void back_plan(ctest_t *test, uint8_t channel, int64_t due_utc) {
    posts_entry *entry = &back_posts.entries[back_posts.count];
    const ev_head approved = {.kind = EDITORIAL_POST_APPROVED, .len = sizeof(editorial_post_approved)};
    const ev_head scheduled = {.kind = EDITORIAL_POST_SCHEDULED, .len = sizeof(editorial_post_scheduled)};
    editorial_post_approved yes = {.revision = 1u, .person = 7u};
    editorial_post_scheduled plan = {.due_utc = due_utc, .revision = 1u, .channel = channel};
    back_posts.count += 1u;
    memcpy(entry->post_id, &back_posts.count, sizeof back_posts.count);
    entry->channel = channel;
    entry->revision = 1u;
    entry->origin = EDITORIAL_ORIGIN_PERSON;
    entry->state = EDITORIAL_POST_SCHEDULED_STATE;
    memcpy(yes.post_id, entry->post_id, sizeof yes.post_id);
    memcpy(plan.post_id, entry->post_id, sizeof plan.post_id);
    CHECK(test, schedule_fold(&back_schedule, &approved, &yes));
    CHECK(test, schedule_fold(&back_schedule, &scheduled, &plan));
}

static const char *back_says(const posting_setup_switch *facts, size_t cap) {
    posting_view_buf buf = {.data = back_text, .cap = cap};
    memset(back_text, 0, sizeof back_text);
    posting_setup_switch_put_going(&buf, facts);
    return back_text;
}

static void t_posting_setup_switch_names_only_what_is_ahead_on_this_channel(ctest_t *test) {
    back_clear();
    back_plan(test, BACK_CHANNEL, BACK_NOW);
    back_plan(test, BACK_CHANNEL + 1u, BACK_AHEAD);
    CHECK_EQ_STR(test, back_says(&BACK_FACTS, sizeof back_text - 1u), "");
    back_plan(test, BACK_CHANNEL, BACK_AHEAD);
    CHECK_EQ_STR(test, back_says(&BACK_FACTS, sizeof back_text - 1u),
                 "These posts go out by themselves again; if a person already posted one of them there,"
                 " stop it, or it is online twice:\n(written by a person): on 2026-12-11 15:40Z; to stop it call withdraw"
                 " with post_id=03000000000000000000000000000000\n");
}

static void t_posting_setup_switch_says_that_the_channel_is_off(ctest_t *test) {
    posting_setup_switch facts = BACK_FACTS;
    facts.is_off = 1u;
    back_clear();
    back_plan(test, BACK_CHANNEL, BACK_AHEAD);
    CHECK(test, strstr(back_says(&facts, sizeof back_text - 1u), "by themselves once the channel is switched on; if a person already") != NULL);
}

static void t_posting_setup_switch_counts_what_has_no_room(ctest_t *test) {
    back_clear();
    for (uint32_t round = 0; round < 3u; round++) back_plan(test, BACK_CHANNEL, BACK_AHEAD);
    CHECK(test, strstr(back_says(&BACK_FACTS, 2u * POSTING_SETUP_SWITCH_ROOM), "\nand 2 more; waiting does not list a planned post:"
          " call where with the event_id of its event, or show with its post_id\n") != NULL);
}

CTEST_SUITE("posting_setup_switch",
            {"names_only_what_is_ahead_on_this_channel", t_posting_setup_switch_names_only_what_is_ahead_on_this_channel},
            {"says_that_the_channel_is_off", t_posting_setup_switch_says_that_the_channel_is_off},
            {"counts_what_has_no_room", t_posting_setup_switch_counts_what_has_no_room})
