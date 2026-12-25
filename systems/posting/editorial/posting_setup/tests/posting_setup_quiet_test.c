#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_setup/tests/posting_setup_bench.h"

enum { QUIET_CHANNEL = 1, QUIET_REVISION = 2, QUIET_DAY_S = 86400, QUIET_LIMIT_S = 3600, QUIET_RULE_TOOL = 18, QUIET_MANY = 12 };

static const char QUIET_LEAD[] = "These posts are due already and have not left. On a quiet day they do not go out. "
                               "Withdraw a post that should not go out at all:\n";
static const char QUIET_LINE[] = "- action=withdraw post_id=01000000000000000000000000000000 channel=1 title=(written by a person)\n";

static posting_setup_bench quiet_bench;

static int32_t quiet_today(void) {
    return rules_local_day(&posting_setup_bench_rules()->zone, POSTING_SETUP_BENCH_START_UTC);
}

static void quiet_open(ctest_t *test, uint8_t posts) {
    const char *owners[1] = {"owner@venue-example.test"};
    const editorial_missed_limit_set limit = {.limit_s = QUIET_LIMIT_S};
    CHECK(test, posting_setup_bench_open(&quiet_bench));
    CHECK_EQ_I64(test, posting_setup_bench_add_person(&quiet_bench, 1u, "Owner", owners[0]), EVTEST_OK);
    CHECK_EQ_I64(test, posting_setup_bench_seed_owners(&quiet_bench, owners, 1u, 100), EVTEST_OK);
    CHECK(test, schedule_set_missed_limit(posting_setup_bench_schedule(), limit.limit_s));
    for (uint8_t slot = 0; slot < posts; slot++) {
        posts_entry *entry = &posting_setup_bench_posts()->entries[slot];
        posting_content_pub *pub = &posting_setup_bench_content()->pubs[slot];
        *entry = (posts_entry){.post_id = {(uint8_t)(slot + 1u)}, .revision = QUIET_REVISION, .state = EDITORIAL_POST_APPROVED_STATE,
                               .channel = QUIET_CHANNEL, .origin = EDITORIAL_ORIGIN_PERSON};
        *pub = (posting_content_pub){.pub_id = {(uint8_t)(slot + 1u)}, .post_id = {(uint8_t)(slot + 1u)}, .revision = QUIET_REVISION, .used = 1,
                                     .due_utc = POSTING_SETUP_BENCH_START_UTC - 60, .channel = QUIET_CHANNEL, .mode = EDITORIAL_MODE_API,
                                     .state = EDITORIAL_PUB_DUE_STATE};
    }
    posting_setup_bench_posts()->count = posts;
}

static void quiet_ask(ctest_t *test, const char *args) {
    const posting_setup_bench_call call = {.tool = QUIET_RULE_TOOL, .caller = 1u, .person = 1u, .args = args};
    CHECK_EQ_I64(test, posting_setup_bench_ask(&quiet_bench, &call), EVTEST_OK);
    CHECK_EQ_U64(test, quiet_bench.reply_error, 0);
}

static void quiet_ask_date(ctest_t *test, int32_t ahead) {
    char args[64];
    (void)snprintf(args, sizeof args, "{\"kind\":\"quiet_date_add\",\"local_day\":%d}", quiet_today() + ahead);
    quiet_ask(test, args);
}

static void quiet_ask_weekdays(ctest_t *test, int channel, unsigned weekdays) {
    char args[128];
    (void)snprintf(args, sizeof args, "{\"kind\":\"cadence\",\"channel\":%d,\"pref_hour\":12,\"pref_minute\":0,\"quiet_weekdays\":%u,\"order_rank\":0}",
                   channel, weekdays);
    quiet_ask(test, args);
}

static bool quiet_names_it(void) {
    return strstr(quiet_bench.reply_text, QUIET_LEAD) != NULL && strstr(quiet_bench.reply_text, QUIET_LINE) != NULL;
}

static bool quiet_names_nothing(void) {
    return strcmp(quiet_bench.reply_text, "Added quiet date.\n") == 0 || strcmp(quiet_bench.reply_text, "Updated cadence rule.\n") == 0;
}

static void t_a_due_post_is_named(ctest_t *test) {
    const unsigned today = 1u << rules_weekday(quiet_today());
    quiet_open(test, 1);
    quiet_ask_date(test, 0);
    CHECK(test, quiet_names_it());
    quiet_ask_weekdays(test, QUIET_CHANNEL, today);
    CHECK(test, quiet_names_it());
    quiet_ask_weekdays(test, QUIET_CHANNEL, 127u ^ today);
    CHECK(test, quiet_names_nothing());
    quiet_ask_weekdays(test, QUIET_CHANNEL + 1, 127u);
    CHECK(test, quiet_names_nothing());
}

static void t_a_day_that_was_quiet_changes_nothing(ctest_t *test) {
    const editorial_rule_quiet_date date = {.local_day = quiet_today()};
    const ev_head head = {.kind = EDITORIAL_RULE_QUIET_DATE_SET, .len = sizeof date, .seq = 9};
    quiet_open(test, 1);
    CHECK(test, rules_fold(posting_setup_bench_rules(), &head, &date));
    quiet_ask_weekdays(test, QUIET_CHANNEL, 127u);
    CHECK(test, quiet_names_nothing());
}

static void t_the_days_until_the_limit_count(ctest_t *test) {
    const int64_t midnight = (POSTING_SETUP_BENCH_START_UTC / QUIET_DAY_S + 1) * QUIET_DAY_S;
    quiet_open(test, 1);
    posting_setup_bench_content()->pubs[0].due_utc = midnight - QUIET_LIMIT_S;
    quiet_ask_date(test, 1);
    CHECK(test, quiet_names_it());
    posting_setup_bench_content()->pubs[0].due_utc = midnight - QUIET_LIMIT_S - 1;
    quiet_ask_date(test, 1);
    CHECK(test, quiet_names_nothing());
    quiet_ask_date(test, -1);
    CHECK(test, quiet_names_nothing());
}

static void quiet_check(ctest_t *test, bool is_named) {
    quiet_ask_date(test, 0);
    CHECK(test, is_named ? quiet_names_it() : quiet_names_nothing());
    quiet_open(test, 1);
}

static void t_only_what_still_leaves_is_named(ctest_t *test) {
    posting_content_pub *pub = &posting_setup_bench_content()->pubs[0];
    quiet_open(test, 1);
    pub->state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    quiet_check(test, true);
    pub->mode = EDITORIAL_MODE_DESK;
    quiet_check(test, true);
    pub->state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    pub->sent.has_left = 1;
    quiet_check(test, false);
    pub->state = EDITORIAL_PUB_LIVE_STATE;
    quiet_check(test, false);
    pub->is_closed = 1;
    quiet_check(test, false);
    pub->mode = EDITORIAL_MODE_MANUAL;
    quiet_check(test, false);
    pub->due_utc = 0;
    quiet_check(test, false);
    pub->used = 0;
    quiet_check(test, false);
}

static void t_only_an_approved_post_is_named(ctest_t *test) {
    posts_entry *entry = &posting_setup_bench_posts()->entries[0];
    quiet_open(test, 1);
    entry->state = EDITORIAL_POST_SCHEDULED_STATE;
    quiet_check(test, true);
    entry->state = EDITORIAL_POST_WITHDRAWN_STATE;
    quiet_check(test, false);
    entry->revision = QUIET_REVISION + 1;
    quiet_check(test, false);
    posting_setup_bench_posts()->count = 0;
    entry->post_id[0] = 200;
    quiet_check(test, false);
}

static void t_more_than_a_reply_should_hold(ctest_t *test) {
    quiet_open(test, QUIET_MANY);
    quiet_ask_date(test, 0);
    CHECK(test, quiet_names_it());
    CHECK(test, strstr(quiet_bench.reply_text, "post_id=0a000000") != NULL);
    CHECK(test, strstr(quiet_bench.reply_text, "post_id=0b000000") == NULL);
    CHECK(test, strstr(quiet_bench.reply_text, "\n- and 2 more\n") != NULL);
}

CTEST_SUITE("posting_setup_quiet", {"a_due_post_is_named", t_a_due_post_is_named},
            {"a_day_that_was_quiet_changes_nothing", t_a_day_that_was_quiet_changes_nothing},
            {"the_days_until_the_limit_count", t_the_days_until_the_limit_count},
            {"only_what_still_leaves_is_named", t_only_what_still_leaves_is_named},
            {"only_an_approved_post_is_named", t_only_an_approved_post_is_named},
            {"more_than_a_reply_should_hold", t_more_than_a_reply_should_hold})
