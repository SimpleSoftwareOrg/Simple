#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

enum {
    POST_FACTS_TEST_CHANNEL = 1,
    POST_FACTS_TEST_NOW_UTC = 1800000000
};

static const uint8_t POST_FACTS_POST_ID[EDITORIAL_ID_BYTES] = {0x10, 0x01};
static const uint8_t POST_FACTS_PUB_ID[EDITORIAL_ID_BYTES] = {0x30, 0x01};

static posts_state post_facts_posts;
static publications_book post_facts_pubs;
static pub_follow_state post_facts_follow;
static pub_marks_state post_facts_marks;
static posting_content_state post_facts_content;
static posting_alerts_state post_facts_alerts;
static rules_state post_facts_rules;
static posting_approve_ask post_facts_approve_ask;
static posting_view_facts post_facts_view;

static void post_facts_reset(void) {
    memset(&post_facts_posts, 0, sizeof post_facts_posts);
    memset(&post_facts_pubs, 0, sizeof post_facts_pubs);
    memset(&post_facts_follow, 0, sizeof post_facts_follow);
    memset(&post_facts_marks, 0, sizeof post_facts_marks);
    memset(&post_facts_content, 0, sizeof post_facts_content);
    memset(&post_facts_alerts, 0, sizeof post_facts_alerts);
    memset(&post_facts_rules, 0, sizeof post_facts_rules);
    memset(&post_facts_approve_ask, 0, sizeof post_facts_approve_ask);
    post_facts_view = (posting_view_facts){
        .posts = &post_facts_posts,
        .pubs = &post_facts_pubs,
        .follow = &post_facts_follow,
        .marks = &post_facts_marks,
        .content = &post_facts_content,
        .alerts = &post_facts_alerts,
        .rules = &post_facts_rules,
        .approve_ask = &post_facts_approve_ask,
        .now_utc = POST_FACTS_TEST_NOW_UTC,
    };
}

static void post_facts_seed_live(ctest_t *test) {
    post_facts_posts.entries[0] = (posts_entry){
        .revision = 1u,
        .state = EDITORIAL_POST_SCHEDULED_STATE,
        .channel = POST_FACTS_TEST_CHANNEL,
        .event_start_utc = POST_FACTS_TEST_NOW_UTC + 3600,
    };
    memcpy(post_facts_posts.entries[0].post_id, POST_FACTS_POST_ID, EDITORIAL_ID_BYTES);
    post_facts_pubs.records[0] = (publications_record){
        .revision = 1u,
        .state = EDITORIAL_PUB_LIVE_STATE,
        .channel = POST_FACTS_TEST_CHANNEL,
    };
    memcpy(post_facts_pubs.records[0].pub_id, POST_FACTS_PUB_ID, EDITORIAL_ID_BYTES);
    memcpy(post_facts_pubs.records[0].post_id, POST_FACTS_POST_ID, EDITORIAL_ID_BYTES);
    post_facts_pubs.count = 1u;
    CHECK(test, posting_pub_index_insert(post_facts_pubs.index, POST_FACTS_PUB_ID, 0u));
    post_facts_content.pubs[0] = (posting_content_pub){
        .used = 1u,
        .revision = 1u,
        .state = EDITORIAL_PUB_LIVE_STATE,
        .channel = POST_FACTS_TEST_CHANNEL,
    };
    memcpy(post_facts_content.pubs[0].pub_id, POST_FACTS_PUB_ID, EDITORIAL_ID_BYTES);
    memcpy(post_facts_content.pubs[0].post_id, POST_FACTS_POST_ID, EDITORIAL_ID_BYTES);
}

static void t_approve_reset_clears_count_and_marks(ctest_t *test) {
    post_facts_reset();
    post_facts_approve_ask.marks[0] = POSTING_APPROVE_REFUSES;
    post_facts_approve_ask.asked_count = 3u;
    posting_approve_reset(&post_facts_approve_ask);
    CHECK_EQ_U64(test, post_facts_approve_ask.marks[0], POSTING_APPROVE_NOT_ASKED);
    CHECK_EQ_U64(test, post_facts_approve_ask.asked_count, 0u);
    CHECK_EQ_U64(test, posting_facts_may_approve(NULL, NULL), POSTING_APPROVE_NOT_ASKED);
}

static void t_all_present_requires_every_table(ctest_t *test) {
    post_facts_reset();
    CHECK(test, !posting_facts_all_present(&post_facts_view));
}

static void t_online_and_rows_phase_follow_event(ctest_t *test) {
    post_facts_reset();
    post_facts_seed_live(test);
    const post_known_books books = posting_facts_books(&post_facts_view);
    CHECK(test, posting_facts_is_online(&post_facts_view, POST_FACTS_POST_ID));
    CHECK(test, !posting_facts_is_gone(&post_facts_view, POST_FACTS_POST_ID));
    CHECK(test, post_known_is_ahead(&books, &post_facts_posts.entries[0], post_facts_view.now_utc));
    CHECK(test, !posting_rows_closed(&post_facts_view, &post_facts_posts.entries[0], NULL));
}

static void t_unsent_text_only_when_newer_revision(ctest_t *test) {
    post_facts_reset();
    post_facts_seed_live(test);
    CHECK(test, posting_facts_unsent_text(&post_facts_view, &post_facts_posts.entries[0]) == NULL);
    post_facts_posts.entries[0].revision = 2u;
    CHECK(test, posting_facts_unsent_text(&post_facts_view, &post_facts_posts.entries[0]) != NULL);
    post_facts_posts.entries[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    CHECK(test, posting_facts_unsent_text(&post_facts_view, &post_facts_posts.entries[0]) == NULL);
}

static bool quiet_step_says(const char *words) {
    const lost_words_step step = posting_facts_quiet_step(&post_facts_view, &post_facts_posts.entries[0]);
    return strcmp(step.action, "withdraw") == 0 && strcmp(step.todo, words) == 0;
}

static void t_all_days_quiet_respects_bound_and_weekdays(ctest_t *test) {
    editorial_rule_cadence_set cadence = {.channel = POST_FACTS_TEST_CHANNEL, .max_per_day = 2u, .quiet_weekdays = 0x7Fu};
    ev_head head = {.len = sizeof cadence, .kind = EDITORIAL_RULE_CADENCE_SET, .seq = 2u};
    post_facts_reset();
    post_facts_seed_live(test);
    post_facts_rules.zone_set = 1u;
    CHECK(test, !posting_facts_all_days_quiet(&post_facts_view, &post_facts_posts.entries[0]));
    CHECK(test, rules_fold(&post_facts_rules, &head, &cadence));
    CHECK(test, posting_facts_all_days_quiet(&post_facts_view, &post_facts_posts.entries[0]));
    post_facts_posts.entries[0].event_start_utc = POST_FACTS_TEST_NOW_UTC + 80 * 86400;
    CHECK(test, posting_facts_all_days_quiet(&post_facts_view, &post_facts_posts.entries[0]));
    CHECK(test, quiet_step_says("withdraw it; every day left before the event is a quiet day"));
    cadence.quiet_weekdays = 0x3Fu;
    head.seq = 3u;
    CHECK(test, rules_fold(&post_facts_rules, &head, &cadence));
    CHECK(test, !posting_facts_all_days_quiet(&post_facts_view, &post_facts_posts.entries[0]));
    CHECK(test, quiet_step_says("withdraw it, or schedule it for a day that is not quiet"));
}

static void t_quiet_day_waits_only_when_approval_holds(ctest_t *test) {
    static const char word[] = "forbidden";
    static const char text[] = "say forbidden now";
    editorial_rule_term term = {.term_bytes = sizeof word - 1u};
    uint8_t term_buf[sizeof term + sizeof word];
    editorial_rule_cadence_set cadence = {.channel = POST_FACTS_TEST_CHANNEL, .max_per_day = 2u, .quiet_weekdays = 0x7Fu};
    ev_head head = {.len = sizeof cadence, .kind = EDITORIAL_RULE_CADENCE_SET, .seq = 2u};
    ev_head term_head = {.len = (uint32_t)(sizeof term + sizeof word - 1u), .kind = EDITORIAL_RULE_TERM_ADDED, .seq = 3u};
    post_facts_reset();
    post_facts_seed_live(test);
    memset(&post_facts_pubs, 0, sizeof post_facts_pubs);
    memset(&post_facts_content, 0, sizeof post_facts_content);
    post_facts_posts.entries[0].state = EDITORIAL_POST_APPROVED_STATE;
    post_facts_posts.entries[0].text_bytes = (uint32_t)(sizeof text - 1u);
    memcpy(post_facts_posts.texts[0], text, sizeof text - 1u);
    memcpy(term_buf, &term, sizeof term);
    memcpy(term_buf + sizeof term, word, sizeof word - 1u);
    post_facts_rules.zone_set = 1u;
    CHECK(test, rules_fold(&post_facts_rules, &head, &cadence));
    CHECK(test, posting_facts_waits_for_its_day(&post_facts_view, &post_facts_posts.entries[0]));
    CHECK(test, rules_fold(&post_facts_rules, &term_head, term_buf));
    CHECK(test, !posting_facts_waits_for_its_day(&post_facts_view, &post_facts_posts.entries[0]));
}

CTEST_SUITE("posting_facts_base",
            {"quiet_day_waits_only_when_approval_holds", t_quiet_day_waits_only_when_approval_holds},
            {"approve_reset_clears_count_and_marks", t_approve_reset_clears_count_and_marks},
            {"all_present_requires_every_table", t_all_present_requires_every_table},
            {"online_and_rows_phase_follow_event", t_online_and_rows_phase_follow_event},
            {"unsent_text_only_when_newer_revision", t_unsent_text_only_when_newer_revision},
            {"all_days_quiet_respects_bound_and_weekdays", t_all_days_quiet_respects_bound_and_weekdays})
