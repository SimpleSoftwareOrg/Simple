#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/form_setup/tests/form_setup_bench.h"

typedef struct form_setup_dispatch_case {
    const char *args;
    const char *reply;
    uint32_t person;
    uint16_t event_kind;
    uint8_t is_error;
    uint8_t outcome;
    uint8_t reason;
    uint8_t has_event;
} form_setup_dispatch_case;

static const char FORM_SETUP_NOT_OWNER[] =
    "Refused: only an active owner may use posting setup actions.\n";

static const form_setup_dispatch_case FORM_SETUP_DISPATCH_CASES[] = {
    {.args = "{\"kind\":\"week_batch_add\",\"channel\":2}",
     .reply = "Updated week batch rule.\n",
     .person = 1u, .event_kind = EDITORIAL_RULE_WEEK_BATCH_SET, .has_event = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .reason = 0u},
    {.args = "{\"kind\":\"week_batch_add\",\"channel\":17}",
     .reply = "Refused: week_batch_add or week_batch_remove needs channel 1..16.\n",
     .person = 1u, .event_kind = EDITORIAL_RULE_WEEK_BATCH_SET, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_INVALID, .reason = 5u},
    {.args = "{\"kind\":\"week_batch_add\",\"channel\":2}",
     .reply = FORM_SETUP_NOT_OWNER,
     .person = 2u, .event_kind = EDITORIAL_RULE_WEEK_BATCH_SET, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_REFUSED, .reason = 2u},
    {.args = "{\"kind\":\"week_batch_remove\",\"channel\":1}",
     .reply = "Updated week batch rule.\n",
     .person = 1u, .event_kind = EDITORIAL_RULE_WEEK_BATCH_SET, .has_event = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .reason = 0u},
    {.args = "{\"kind\":\"week_batch_remove\",\"channel\":17}",
     .reply = "Refused: week_batch_add or week_batch_remove needs channel 1..16.\n",
     .person = 1u, .event_kind = EDITORIAL_RULE_WEEK_BATCH_SET, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_INVALID, .reason = 5u},
    {.args = "{\"kind\":\"week_batch_remove\",\"channel\":1}",
     .reply = FORM_SETUP_NOT_OWNER,
     .person = 2u, .event_kind = EDITORIAL_RULE_WEEK_BATCH_SET, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_REFUSED, .reason = 2u},
    {.args = "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":2,\"story\":true}",
     .reply = "Updated route story setting.\n",
     .person = 1u, .event_kind = EDITORIAL_ROUTE_STORY_SET, .has_event = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .reason = 0u},
    {.args = "{\"kind\":\"route_story\",\"route_id\":65,\"channel\":1,\"story\":true}",
     .reply = "Refused: route_story needs route_id 0..64, channel 1..16 and story boolean.\n",
     .person = 1u, .event_kind = EDITORIAL_ROUTE_STORY_SET, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_INVALID, .reason = 5u},
    {.args = "{\"kind\":\"route_story\",\"route_id\":1,\"channel\":2,\"story\":true}",
     .reply = FORM_SETUP_NOT_OWNER,
     .person = 2u, .event_kind = EDITORIAL_ROUTE_STORY_SET, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_REFUSED, .reason = 2u},
    {.args = "{\"kind\":\"route_form\",\"route_id\":1,\"channel\":1,\"parts\":[\"title\",\"date\"],"
             "\"date_style\":\"short\",\"image_max\":1}",
     .reply = "Drafts for route 1: title, short date, no prices, Bulgarian, at most 1 picture.\n",
     .person = 1u, .event_kind = EDITORIAL_ROUTE_FORM_SET, .has_event = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .reason = 0u},
    {.args = "{\"kind\":\"route_form\",\"route_id\":1,\"channel\":0,\"parts\":[\"title\"]}",
     .reply = "Refused: channel must be 1..16.\n",
     .person = 1u, .event_kind = EDITORIAL_ROUTE_FORM_SET, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_INVALID, .reason = 3u},
    {.args = "{\"kind\":\"route_form\",\"route_id\":1,\"channel\":1,\"enabled\":false}",
     .reply = FORM_SETUP_NOT_OWNER,
     .person = 2u, .event_kind = EDITORIAL_ROUTE_FORM_SET, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_REFUSED, .reason = 2u},
    {.args = "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"as=jpeg/\"}",
     .reply = "Calendar pictures of channel 1 go out with the prefix as=jpeg/, except finished JPEGs.\n",
     .person = 1u, .event_kind = EDITORIAL_IMAGE_FORM_SET, .has_event = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .reason = 0u},
    {.args = "{\"kind\":\"image_form\",\"channel\":0,\"prefix\":\"\"}",
     .reply = "Refused: channel must be 1..16.\n",
     .person = 1u, .event_kind = EDITORIAL_IMAGE_FORM_SET, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_INVALID, .reason = 3u},
    {.args = "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"\"}",
     .reply = FORM_SETUP_NOT_OWNER,
     .person = 2u, .event_kind = EDITORIAL_IMAGE_FORM_SET, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_REFUSED, .reason = 2u},
    {.args = "{\"kind\":\"test_account\",\"channel\":1,\"enabled\":true}",
     .reply = "Channel 1 posts with the TEST bot (key TELEGRAM_BOT_TOKEN_TEST). "
              "A post approved for the live bot needs a new approval.\n",
     .person = 1u, .event_kind = EDITORIAL_CHANNEL_ACCOUNT, .has_event = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .reason = 0u},
    {.args = "{\"kind\":\"test_account\",\"channel\":0,\"enabled\":true}",
     .reply = "Refused: channel must be 1..16.\n",
     .person = 1u, .event_kind = EDITORIAL_CHANNEL_ACCOUNT, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_INVALID, .reason = 3u},
    {.args = "{\"kind\":\"test_account\",\"channel\":1,\"enabled\":true}",
     .reply = FORM_SETUP_NOT_OWNER,
     .person = 2u, .event_kind = EDITORIAL_CHANNEL_ACCOUNT, .is_error = 1u,
     .outcome = EDITORIAL_SETUP_OUTCOME_REFUSED, .reason = 2u},
};

static void form_setup_dispatch_seed(ctest_t *test) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    CHECK(test, form_setup_bench_open());
    CHECK_EQ_U64(test, rules_apply_zone(form_setup_bench_rules(), &zone), RULES_OK);
    form_setup_bench_rules()->week_batch[0] = 1u;
    form_setup_bench_route(1u, 1u, "bg");
}

static uint32_t form_setup_dispatch_events(void) {
    return form_setup_bench_count(EDITORIAL_RULE_WEEK_BATCH_SET) +
           form_setup_bench_count(EDITORIAL_ROUTE_STORY_SET) +
           form_setup_bench_count(EDITORIAL_ROUTE_FORM_SET) +
           form_setup_bench_count(EDITORIAL_IMAGE_FORM_SET) +
           form_setup_bench_count(EDITORIAL_CHANNEL_ACCOUNT);
}

static void form_setup_dispatch_check(ctest_t *test, const form_setup_dispatch_case *row) {
    editorial_setup_audited audit;
    form_setup_dispatch_seed(test);
    CHECK_EQ_I64(test, form_setup_bench_call(row->args, row->person, 18u), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_CALL_REPLY), 1u);
    CHECK_EQ_STR(test, form_setup_bench_reply(), row->reply);
    CHECK_EQ_I64(test, form_setup_bench_failed() ? 1 : 0, row->is_error != 0u ? 1 : 0);
    CHECK_EQ_U64(test, form_setup_bench_count(row->event_kind), row->has_event);
    CHECK_EQ_U64(test, form_setup_dispatch_events(), row->has_event);
    CHECK(test, form_setup_bench_audit(&audit));
    CHECK_EQ_U64(test, audit.setting_kind, 18u);
    CHECK_EQ_U64(test, audit.outcome, row->outcome);
    CHECK_EQ_U64(test, audit.reason, row->reason);
}

static void t_every_kind_answers_exactly_once_with_todays_reply(ctest_t *test) {
    size_t count = sizeof FORM_SETUP_DISPATCH_CASES / sizeof FORM_SETUP_DISPATCH_CASES[0];
    for (size_t index = 0u; index < count; index++) {
        form_setup_dispatch_check(test, &FORM_SETUP_DISPATCH_CASES[index]);
    }
}

CTEST_SUITE("form_setup_dispatch",
            {"every_kind_answers_exactly_once_with_todays_reply",
             t_every_kind_answers_exactly_once_with_todays_reply})
