#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/week_rule_setup/tests/week_rule_setup_bench.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

static void week_rule_setup_test_set_zone(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    CHECK_EQ_U64(test, rules_apply_zone(week_rule_setup_bench_rules(), &zone), RULES_OK);
}

static void week_rule_setup_test_open(ctest_t *test) {
    CHECK(test, week_rule_setup_bench_open());
    week_rule_setup_bench_seed_owner("owner@example.test");
}

static bool week_rule_setup_test_rule_out(ctest_t *test, uint8_t channel, uint8_t enabled) {
    ev_head head;
    const unsigned char *payload = NULL;
    editorial_rule_week_batch event;
    if (week_rule_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET) != 1u) return false;
    if (!week_rule_setup_bench_output(EDITORIAL_RULE_WEEK_BATCH_SET, 0u, &head, &payload)) return false;
    if (head.len != sizeof event) return false;
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.channel, channel);
    CHECK_EQ_U64(test, event.enabled, enabled);
    return true;
}

static bool week_rule_setup_test_reply_error(uint8_t expected_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply reply;
    if (!week_rule_setup_bench_output(EDITORIAL_CALL_REPLY, 0u, &head, &payload)) return false;
    if (head.len < sizeof reply) return false;
    memcpy(&reply, payload, sizeof reply);
    return reply.is_error == expected_error;
}

static void t_week_rule_setup_owner_adds_and_removes(ctest_t *test) {
    editorial_setup_audited audit;
    ev_head head;
    const unsigned char *payload = NULL;
    week_rule_setup_test_open(test);
    week_rule_setup_test_set_zone(test);
    CHECK_EQ_I64(test, week_rule_setup_bench_submit("{\"kind\":\"week_batch_add\",\"channel\":2}", 1u, 1u, 18u),
                 EVTEST_OK);
    CHECK(test, week_rule_setup_test_rule_out(test, 2u, 1u));
    CHECK(test, week_rule_setup_test_reply_error(0u));
    CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_SETUP_AUDITED), 1u);
    CHECK(test, week_rule_setup_bench_output(EDITORIAL_SETUP_AUDITED, 0u, &head, &payload));
    memcpy(&audit, payload, sizeof audit);
    CHECK_EQ_U64(test, audit.setting_kind, 18u);
    CHECK_EQ_U64(test, audit.outcome, EDITORIAL_SETUP_OUTCOME_ALLOWED);
    week_rule_setup_bench_rules()->week_batch[1] = 1u;
    CHECK_EQ_I64(test, week_rule_setup_bench_submit("{\"kind\":\"week_batch_remove\",\"channel\":2}", 1u, 1u, 18u),
                 EVTEST_OK);
    CHECK(test, week_rule_setup_test_rule_out(test, 2u, 0u));
    CHECK(test, week_rule_setup_test_reply_error(0u));
}

static void t_week_rule_setup_refuses_duplicate_missing_and_no_zone(ctest_t *test) {
    week_rule_setup_test_open(test);
    CHECK_EQ_I64(test, week_rule_setup_bench_submit("{\"kind\":\"week_batch_add\",\"channel\":1}", 1u, 1u, 18u),
                 EVTEST_OK);
    CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
    CHECK(test, week_rule_setup_test_reply_error(1u));
    week_rule_setup_test_set_zone(test);
    week_rule_setup_bench_rules()->week_batch[0] = 1u;
    CHECK_EQ_I64(test, week_rule_setup_bench_submit("{\"kind\":\"week_batch_add\",\"channel\":1}", 1u, 1u, 18u),
                 EVTEST_OK);
    CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
    CHECK(test, week_rule_setup_bench_open());
    week_rule_setup_bench_seed_owner("owner@example.test");
    week_rule_setup_test_set_zone(test);
    CHECK_EQ_I64(test, week_rule_setup_bench_submit("{\"kind\":\"week_batch_remove\",\"channel\":1}", 1u, 1u, 18u),
                 EVTEST_OK);
    CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
}

static void t_week_rule_setup_bad_args_and_non_owner(ctest_t *test) {
    week_rule_setup_test_open(test);
    week_rule_setup_test_set_zone(test);
    CHECK_EQ_I64(test, week_rule_setup_bench_submit("{\"kind\":\"week_batch_add\",\"channel\":17}", 1u, 1u, 18u),
                 EVTEST_OK);
    CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
    CHECK(test, week_rule_setup_test_reply_error(1u));
    CHECK_EQ_I64(test, week_rule_setup_bench_submit("{\"kind\":\"week_batch_add\",\"channel\":1}", 1u, 2u, 18u),
                 EVTEST_OK);
    CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
    CHECK(test, week_rule_setup_test_reply_error(1u));
    CHECK_EQ_I64(test, week_rule_setup_bench_submit("{\"kind\":\"quiet_date_add\",\"local_day\":5}", 1u, 1u, 18u),
                 EVTEST_OK);
    CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_CALL_REPLY), 0u);
    CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_SETUP_AUDITED), 0u);
}

static bool week_rule_setup_test_story_out(ctest_t *test, uint16_t route_id, uint8_t channel, uint8_t story) {
    ev_head head;
    const unsigned char *payload = NULL;
    editorial_route_story_set event;
    if (week_rule_setup_bench_count(EDITORIAL_ROUTE_STORY_SET) != 1u) return false;
    if (!week_rule_setup_bench_output(EDITORIAL_ROUTE_STORY_SET, 0u, &head, &payload)) return false;
    if (head.len != sizeof event) return false;
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.route_id, route_id);
    CHECK_EQ_U64(test, event.channel, channel);
    CHECK_EQ_U64(test, event.story, story);
    return true;
}

static void week_rule_setup_expect_story_refused(ctest_t *test, const char *args) {
    CHECK(test, week_rule_setup_bench_open());
    week_rule_setup_bench_seed_owner("owner@example.test");
    CHECK_EQ_I64(test, week_rule_setup_bench_submit(args, 1u, 1u, 18u), EVTEST_OK);
    CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_ROUTE_STORY_SET), 0u);
    CHECK(test, week_rule_setup_test_reply_error(1u));
}

static void t_week_rule_setup_owner_sets_route_story(ctest_t *test) {
    editorial_setup_audited audit;
    ev_head head;
    const unsigned char *payload = NULL;
    week_rule_setup_test_open(test);
    CHECK_EQ_I64(test, week_rule_setup_bench_submit(
        "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":2,\"story\":true}", 1u, 1u, 18u), EVTEST_OK);
    CHECK(test, week_rule_setup_test_story_out(test, 1u, 2u, 1u));
    CHECK(test, week_rule_setup_test_reply_error(0u));
    CHECK(test, week_rule_setup_bench_output(EDITORIAL_SETUP_AUDITED, 0u, &head, &payload));
    memcpy(&audit, payload, sizeof audit);
    CHECK_EQ_U64(test, audit.setting_kind, 18u);
    CHECK_EQ_U64(test, audit.outcome, EDITORIAL_SETUP_OUTCOME_ALLOWED);
    CHECK(test, week_rule_setup_bench_open());
    week_rule_setup_bench_seed_owner("owner@example.test");
    CHECK_EQ_I64(test, week_rule_setup_bench_submit(
        "{\"kind\":\"route_story\",\"route_id\":0,\"channel\":1,\"story\":false}", 1u, 1u, 18u), EVTEST_OK);
    CHECK(test, week_rule_setup_test_story_out(test, 0u, 1u, 0u));
}

static void t_week_rule_setup_refuses_bad_route_story(ctest_t *test) {
    week_rule_setup_expect_story_refused(test,
        "{\"kind\":\"route_story\",\"route_id\":65,\"channel\":1,\"story\":true}");
    week_rule_setup_expect_story_refused(test,
        "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":0,\"story\":true}");
    week_rule_setup_expect_story_refused(test,
        "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":1,\"story\":true,\"extra\":1}");
    week_rule_setup_expect_story_refused(test,
        "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":1}");
    week_rule_setup_expect_story_refused(test,
        "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":1,\"story\":\"yes\"}");
}

static void t_week_rule_setup_leaves_a_worker_alone(ctest_t *test) {
    static const char adds[] = "{\"kind\":\"week_batch_add\",\"channel\":2}";
    week_rule_setup_test_open(test);
    week_rule_setup_test_set_zone(test);
    for (uint8_t caller = 4; caller <= 5; caller++) {
        CHECK_EQ_I64(test, week_rule_setup_bench_submit(adds, caller, 1u, 18u), EVTEST_OK);
        CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
        CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_CALL_REPLY), 0u);
        CHECK_EQ_U64(test, week_rule_setup_bench_count(EDITORIAL_SETUP_AUDITED), 0u);
    }
}

CTEST_SUITE("week_rule_setup",
            {"owner_adds_and_removes", t_week_rule_setup_owner_adds_and_removes},
            {"refuses_duplicate_missing_and_no_zone", t_week_rule_setup_refuses_duplicate_missing_and_no_zone},
            {"bad_args_and_non_owner", t_week_rule_setup_bad_args_and_non_owner},
            {"owner_sets_route_story", t_week_rule_setup_owner_sets_route_story},
            {"refuses_bad_route_story", t_week_rule_setup_refuses_bad_route_story},
            {"leaves_a_worker_alone", t_week_rule_setup_leaves_a_worker_alone})
