#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/form_setup/tests/form_setup_bench.h"

static void form_setup_week_set_zone(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    CHECK_EQ_U64(test, rules_apply_zone(form_setup_bench_rules(), &zone), RULES_OK);
}

static bool form_setup_week_rule_out(ctest_t *test, uint8_t channel, uint8_t enabled) {
    ev_head head;
    const unsigned char *payload = NULL;
    editorial_rule_week_batch event;
    if (form_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET) != 1u) return false;
    if (!form_setup_bench_output_at(EDITORIAL_RULE_WEEK_BATCH_SET, 0u, &head, &payload)) return false;
    if (head.len != sizeof event) return false;
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.channel, channel);
    CHECK_EQ_U64(test, event.enabled, enabled);
    return true;
}

static bool form_setup_week_story_out(ctest_t *test, uint16_t route_id, uint8_t channel, uint8_t story) {
    ev_head head;
    const unsigned char *payload = NULL;
    editorial_route_story_set event;
    if (form_setup_bench_count(EDITORIAL_ROUTE_STORY_SET) != 1u) return false;
    if (!form_setup_bench_output_at(EDITORIAL_ROUTE_STORY_SET, 0u, &head, &payload)) return false;
    if (head.len != sizeof event) return false;
    memcpy(&event, payload, sizeof event);
    CHECK_EQ_U64(test, event.route_id, route_id);
    CHECK_EQ_U64(test, event.channel, channel);
    CHECK_EQ_U64(test, event.story, story);
    return true;
}

static void form_setup_week_expect_story_refused(ctest_t *test, const char *args) {
    CHECK(test, form_setup_bench_open());
    CHECK_EQ_I64(test, form_setup_bench_submit(args), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_ROUTE_STORY_SET), 0u);
    CHECK(test, form_setup_bench_failed());
    CHECK_EQ_STR(test, form_setup_bench_reply(),
                 "Refused: route_story needs route_id 0..64, channel 1..16 and story boolean.\n");
}

static void t_form_setup_week_owner_adds_and_removes(ctest_t *test) {
    editorial_setup_audited audit;
    CHECK(test, form_setup_bench_open());
    form_setup_week_set_zone(test);
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"week_batch_add\",\"channel\":2}"), EVTEST_OK);
    CHECK(test, form_setup_week_rule_out(test, 2u, 1u));
    CHECK(test, !form_setup_bench_failed());
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Updated week batch rule.\n");
    CHECK(test, form_setup_bench_audit(&audit));
    CHECK_EQ_U64(test, audit.setting_kind, 18u);
    CHECK_EQ_U64(test, audit.outcome, EDITORIAL_SETUP_OUTCOME_ALLOWED);
    form_setup_bench_rules()->week_batch[1] = 1u;
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"week_batch_remove\",\"channel\":2}"), EVTEST_OK);
    CHECK(test, form_setup_week_rule_out(test, 2u, 0u));
    CHECK(test, !form_setup_bench_failed());
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Updated week batch rule.\n");
}

static void t_form_setup_week_refuses_duplicate_missing_and_no_zone(ctest_t *test) {
    CHECK(test, form_setup_bench_open());
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"week_batch_add\",\"channel\":1}"), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
    CHECK(test, form_setup_bench_failed());
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Refused: set timezone rule before enabling week batch.\n");
    form_setup_week_set_zone(test);
    form_setup_bench_rules()->week_batch[0] = 1u;
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"week_batch_add\",\"channel\":1}"), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Refused: week batch rule is already on.\n");
    CHECK(test, form_setup_bench_open());
    form_setup_week_set_zone(test);
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"week_batch_remove\",\"channel\":1}"), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Not found: week batch rule is not set.\n");
}

static void t_form_setup_week_bad_args_and_non_owner(ctest_t *test) {
    CHECK(test, form_setup_bench_open());
    form_setup_week_set_zone(test);
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"week_batch_add\",\"channel\":17}"), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
    CHECK(test, form_setup_bench_failed());
    CHECK_EQ_STR(test, form_setup_bench_reply(),
                 "Refused: week_batch_add or week_batch_remove needs channel 1..16.\n");
    CHECK_EQ_I64(test, form_setup_bench_call("{\"kind\":\"week_batch_add\",\"channel\":1}", 2u, 18u), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
    CHECK(test, form_setup_bench_failed());
    CHECK_EQ_STR(test, form_setup_bench_reply(),
                 "Refused: only an active owner may use posting setup actions.\n");
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"quiet_date_add\",\"local_day\":5}"), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_CALL_REPLY), 0u);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_SETUP_AUDITED), 0u);
}

static void t_form_setup_week_owner_sets_route_story(ctest_t *test) {
    editorial_setup_audited audit;
    CHECK(test, form_setup_bench_open());
    CHECK_EQ_I64(test, form_setup_bench_submit(
        "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":2,\"story\":true}"), EVTEST_OK);
    CHECK(test, form_setup_week_story_out(test, 1u, 2u, 1u));
    CHECK(test, !form_setup_bench_failed());
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Updated route story setting.\n");
    CHECK(test, form_setup_bench_audit(&audit));
    CHECK_EQ_U64(test, audit.setting_kind, 18u);
    CHECK_EQ_U64(test, audit.outcome, EDITORIAL_SETUP_OUTCOME_ALLOWED);
    CHECK(test, form_setup_bench_open());
    CHECK_EQ_I64(test, form_setup_bench_submit(
        "{\"kind\":\"route_story\",\"route_id\":0,\"channel\":1,\"story\":false}"), EVTEST_OK);
    CHECK(test, form_setup_week_story_out(test, 0u, 1u, 0u));
}

static void t_form_setup_week_refuses_bad_route_story(ctest_t *test) {
    form_setup_week_expect_story_refused(test,
        "{\"kind\":\"route_story\",\"route_id\":65,\"channel\":1,\"story\":true}");
    form_setup_week_expect_story_refused(test,
        "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":0,\"story\":true}");
    form_setup_week_expect_story_refused(test,
        "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":1,\"story\":true,\"extra\":1}");
    form_setup_week_expect_story_refused(test,
        "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":1}");
    form_setup_week_expect_story_refused(test,
        "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":1,\"story\":\"yes\"}");
}

static void t_form_setup_week_leaves_a_worker_alone(ctest_t *test) {
    static const char adds[] = "{\"kind\":\"week_batch_add\",\"channel\":2}";
    CHECK(test, form_setup_bench_open());
    form_setup_week_set_zone(test);
    for (uint8_t caller = 4; caller <= 5; caller++) {
        CHECK_EQ_I64(test, form_setup_bench_call_as(caller, adds, 1u, 18u), EVTEST_OK);
        CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET), 0u);
        CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_CALL_REPLY), 0u);
        CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_SETUP_AUDITED), 0u);
    }
}

CTEST_SUITE("form_setup_week",
            {"owner_adds_and_removes", t_form_setup_week_owner_adds_and_removes},
            {"refuses_duplicate_missing_and_no_zone", t_form_setup_week_refuses_duplicate_missing_and_no_zone},
            {"bad_args_and_non_owner", t_form_setup_week_bad_args_and_non_owner},
            {"owner_sets_route_story", t_form_setup_week_owner_sets_route_story},
            {"refuses_bad_route_story", t_form_setup_week_refuses_bad_route_story},
            {"leaves_a_worker_alone", t_form_setup_week_leaves_a_worker_alone})
