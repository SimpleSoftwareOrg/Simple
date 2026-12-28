#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"

static char groups_words[256];

static void groups_expect(ctest_t *test, const posting_group *group, uint8_t arg, const char *words) {
    posting_group_line line = {.label = "things", .action = "act", .arg = arg};
    posting_view_buf buf = {.data = groups_words, .cap = sizeof groups_words - 1u};
    memset(groups_words, 0, sizeof groups_words);
    posting_groups_put_line(&buf, 90000000, group, &line);
    CHECK_EQ_STR(test, groups_words, words);
}

static void t_groups_name_the_oldest_item(ctest_t *test) {
    static const int64_t stamps[4] = {50000000, 30000000, 30000000, 40000000};
    static const uint8_t tags[4] = {0x01, 0x31, 0x30, 0x02};
    posting_group group = {.channel = 6u};
    uint8_t item[EDITORIAL_ID_BYTES];
    for (uint32_t index = 0; index < 4u; index++) {
        memset(item, tags[index], sizeof item);
        posting_groups_note(&group, stamps[index], item);
    }
    groups_expect(test, &group, POSTING_ALERT_ARG_POST,
                  "things count=4 oldest_age_s=60 action=act post_id=30303030303030303030303030303030\n");
    groups_expect(test, &group, POSTING_ALERT_ARG_CHANNEL, "things count=4 oldest_age_s=60 action=act channel=6\n");
}

static void t_groups_name_a_site_and_nothing_when_empty(ctest_t *test) {
    posting_group group = {.count = 1u, .oldest_us = 100000000, .site_id = 3u, .reason = 2u};
    groups_expect(test, &group, POSTING_ALERT_ARG_SITE, "things count=1 oldest_age_s=0 action=act site_id=3 reason=2\n");
    groups_expect(test, &group, POSTING_ALERT_ARG_NONE, "things count=1 oldest_age_s=0 action=act\n");
    group.count = 0u;
    groups_expect(test, &group, POSTING_ALERT_ARG_SITE, "things count=0 oldest_age_s=0 action=none\n");
}

static void t_groups_say_what_to_do_first(ctest_t *test) {
    static const char *const labels[] = {"pictures_missing", "drafts", "edited_texts_kept", "stale", "held_batches", "publications_wait", "unknown",
                                         "manual_packs", "posts_stopped", "channels_disabled", "no_destination", "held_back", "quiet_days",
                                         "changes_paused", "no_time", "posts_missed", "plans_lost", "posts_failed",
                                         "posts_not_sent", "event_begun"};
    static const char *const actions[] = {"show", "show", "show", "show", "show", "by reason", "resolve", "manual_posted", "switch_set", "channel_set",
                                          "route_ids_set", "show", "withdraw", "none", "schedule", "schedule", "show", "show", "show", "show"};
    uint32_t kinds = 0u;
    for (uint32_t index = 0; index < POSTING_VIEW_GROUPS - 1u; index++) {
        const posting_group_line *line = &posting_groups_waiting[index].line;
        CHECK_EQ_STR(test, line->label, labels[index]);
        CHECK_EQ_STR(test, line->action == NULL ? "by reason" : line->action, actions[index]);
        kinds |= 1u << posting_groups_waiting[index].kind;
    }
    CHECK_EQ_U64(test, kinds, (1u << POSTING_VIEW_GROUPS) - 2u);
}

static void t_groups_a_lost_plan_says_what_its_text_needs(ctest_t *test) {
    for (uint32_t group = 0u; group < POSTING_VIEW_GROUPS; group++) {
        const uint8_t given = (uint8_t)group;
        const bool is_lost = given == POSTING_VIEW_GROUP_LOST;
        CHECK_EQ_U64(test, posting_groups_on_page(given, EDITORIAL_POST_APPROVED_STATE), is_lost ? POSTING_VIEW_GROUP_NO_TIME : given);
        CHECK_EQ_U64(test, posting_groups_on_page(given, EDITORIAL_POST_STALE_STATE), given);
        CHECK_EQ_U64(test, posting_groups_on_page(given, EDITORIAL_POST_DRAFT), is_lost ? POSTING_VIEW_GROUP_DRAFTS : given);
    }
}

CTEST_SUITE("posting_groups",
            {"a_lost_plan_says_what_its_text_needs", t_groups_a_lost_plan_says_what_its_text_needs},
            {"say_what_to_do_first", t_groups_say_what_to_do_first},
            {"name_the_oldest_item", t_groups_name_the_oldest_item},
            {"name_a_site_and_nothing_when_empty", t_groups_name_a_site_and_nothing_when_empty})
