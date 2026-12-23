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

CTEST_SUITE("posting_groups",
            {"name_the_oldest_item", t_groups_name_the_oldest_item},
            {"name_a_site_and_nothing_when_empty", t_groups_name_a_site_and_nothing_when_empty})
