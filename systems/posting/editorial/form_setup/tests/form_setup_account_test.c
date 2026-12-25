#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/form_setup/tests/form_setup_bench.h"

enum { ACCOUNT_CHANNEL = 1, ACCOUNT_NONE = 0, ACCOUNT_START = 1900000000, ACCOUNT_GOOGLE = 3, ACCOUNT_STRANGER = 2 };

typedef struct account_row {
    const char *enabled;
    const char *says;
    uint8_t held;
    uint8_t written;
    uint8_t refused;
    uint8_t reserved[5];
} account_row;

typedef struct account_busy {
    const char *says;
    uint8_t post_state;
    uint8_t pub_state;
    uint8_t reserved[6];
} account_busy;

static const char ACCOUNT_ASKS[] = "Refused: enabled must be true (the test bot) or false (the live bot).\n";
static const char ACCOUNT_TEST_SET[] =
    "Channel 1 posts with the TEST bot (key TELEGRAM_BOT_TOKEN_TEST). A post approved for the live bot needs a new approval.\n";
static const char ACCOUNT_LIVE_SET[] =
    "Channel 1 posts with the live bot (key TELEGRAM_BOT_TOKEN). A post approved for the test bot needs a new approval.\n";

static const account_row ACCOUNT_ROWS[] = {
    {.enabled = ",\"enabled\":true", .held = ACCOUNT_NONE, .written = EDITORIAL_ACCOUNT_TEST, .says = ACCOUNT_TEST_SET},
    {.enabled = ",\"enabled\":true", .held = EDITORIAL_ACCOUNT_LIVE, .written = EDITORIAL_ACCOUNT_TEST, .says = ACCOUNT_TEST_SET},
    {.enabled = ",\"enabled\":true", .held = EDITORIAL_ACCOUNT_TEST, .says = ACCOUNT_TEST_SET},
    {.enabled = ",\"enabled\":false", .held = EDITORIAL_ACCOUNT_TEST, .written = EDITORIAL_ACCOUNT_LIVE, .says = ACCOUNT_LIVE_SET},
    {.enabled = ",\"enabled\":false", .held = ACCOUNT_NONE, .says = ACCOUNT_LIVE_SET},
    {.enabled = "", .held = EDITORIAL_ACCOUNT_TEST, .refused = 1, .says = ACCOUNT_ASKS},
    {.enabled = ",\"enabled\":\"true\"", .refused = 1, .says = ACCOUNT_ASKS},
    {.enabled = ",\"enabled\":\"\"", .refused = 1, .says = ACCOUNT_ASKS},
    {.enabled = ",\"enabled\":1", .refused = 1, .says = ACCOUNT_ASKS},
    {.enabled = ",\"enabled\":null", .refused = 1, .says = ACCOUNT_ASKS},
    {.enabled = ",\"enabled\":true,\"prefix\":\"\"", .refused = 1, .says = "Refused: test_account takes only channel and enabled.\n"}
};

static const account_busy ACCOUNT_BUSY[] = {
    {.post_state = EDITORIAL_POST_APPROVED_STATE},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .says = "under way. 1 waiting for their time. Withdraw"},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_DUE_STATE,
     .says = "under way. 1 due, being sent, or with a lost answer. Withdraw"},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_IN_FLIGHT_STATE, .says = " 1 due, being sent, or with a lost answer. "},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_UNKNOWN_STATE, .says = " 1 due, being sent, or with a lost answer. "},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_LIVE_STATE, .says = "under way. 1 online before the event, or without"},
    {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_FAILED_STATE}
};

static void account_open(ctest_t *test, uint8_t held) {
    CHECK(test, form_setup_bench_open());
    form_setup_bench_content()->places.channel_account[ACCOUNT_CHANNEL - 1] = held;
}

static void account_ask(ctest_t *test, const char *enabled) {
    char args[128];
    (void)snprintf(args, sizeof args, "{\"kind\":\"test_account\",\"channel\":1%s}", enabled);
    CHECK_EQ_I64(test, form_setup_bench_submit(args), EVTEST_OK);
}

static uint8_t account_written(void) {
    const unsigned char *payload = NULL;
    editorial_channel_account item;
    ev_head head;
    if (form_setup_bench_count(EDITORIAL_CHANNEL_ACCOUNT) == 0u) return ACCOUNT_NONE;
    if (!form_setup_bench_output(EDITORIAL_CHANNEL_ACCOUNT, &head, &payload) || head.len != sizeof item) return UINT8_MAX;
    memcpy(&item, payload, sizeof item);
    return item.channel == ACCOUNT_CHANNEL ? item.account : UINT8_MAX;
}

static void t_every_value_sets_what_it_says(ctest_t *test) {
    for (size_t index = 0; index < sizeof ACCOUNT_ROWS / sizeof ACCOUNT_ROWS[0]; index++) {
        const account_row *row = &ACCOUNT_ROWS[index];
        account_open(test, row->held);
        account_ask(test, row->enabled);
        CHECK_EQ_U64(test, account_written(), row->written);
        CHECK_EQ_STR(test, form_setup_bench_reply(), row->says);
        CHECK(test, form_setup_bench_failed() == (row->refused != 0));
    }
}

static void t_the_channel_and_the_person_are_checked(ctest_t *test) {
    static const char *const wrong[] = {"{\"kind\":\"test_account\",\"channel\":0,\"enabled\":true}",
                                        "{\"kind\":\"test_account\",\"channel\":17,\"enabled\":true}",
                                        "{\"kind\":\"test_account\",\"channel\":\"1\",\"enabled\":true}",
                                        "{\"kind\":\"test_account\",\"enabled\":true}"};
    account_open(test, ACCOUNT_NONE);
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK_EQ_I64(test, form_setup_bench_submit(wrong[index]), EVTEST_OK);
        CHECK_EQ_STR(test, form_setup_bench_reply(), "Refused: channel must be 1..16.\n");
        CHECK_EQ_U64(test, account_written(), ACCOUNT_NONE);
    }
    CHECK_EQ_I64(test, form_setup_bench_call("{\"kind\":\"test_account\",\"channel\":1,\"enabled\":true}", ACCOUNT_STRANGER, 18u), EVTEST_OK);
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Refused: only an active owner may use posting setup actions.\n");
    CHECK_EQ_U64(test, account_written(), ACCOUNT_NONE);
}

static void t_only_a_telegram_channel_has_a_test_bot(ctest_t *test) {
    const editorial_channel_desc google = {.channel = ACCOUNT_CHANNEL, .mode = EDITORIAL_MODE_API, .service = ACCOUNT_GOOGLE, .enabled = 1};
    const editorial_channel_desc manual = {.channel = ACCOUNT_CHANNEL, .mode = EDITORIAL_MODE_MANUAL, .service = 1, .enabled = 1};
    const editorial_channel_desc telegram = {.channel = ACCOUNT_CHANNEL, .mode = EDITORIAL_MODE_API, .service = 1, .enabled = 1};
    const editorial_channel_desc *const kinds[] = {&google, &manual, &telegram};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        bool is_telegram = kinds[index] == &telegram;
        account_open(test, ACCOUNT_NONE);
        form_setup_bench_channel(ACCOUNT_CHANNEL, kinds[index]);
        account_ask(test, ",\"enabled\":true");
        CHECK_EQ_STR(test, form_setup_bench_reply(),
                     is_telegram ? ACCOUNT_TEST_SET : "Refused: only a Telegram channel (mode 1, service 1) has a test bot.\n");
        CHECK_EQ_U64(test, account_written(), is_telegram ? EDITORIAL_ACCOUNT_TEST : ACCOUNT_NONE);
        account_ask(test, ",\"enabled\":false");
        CHECK_EQ_STR(test, form_setup_bench_reply(), ACCOUNT_LIVE_SET);
    }
}

static void account_put_post(const account_busy *row) {
    posting_content_state *content = form_setup_bench_content();
    content->posts[0] = (posting_content_post){.post_id = {0xAB}, .event_id = {7}, .event_start_utc = ACCOUNT_START, .revision = 1,
                                               .channel = ACCOUNT_CHANNEL, .state = row->post_state, .used = 1};
    content->pubs[0] = (posting_content_pub){.pub_id = {5}, .post_id = {0xAB}, .due_utc = 1, .revision = 1, .channel = ACCOUNT_CHANNEL,
                                             .mode = EDITORIAL_MODE_API, .state = row->pub_state, .used = row->pub_state != 0 ? 1 : 0};
}

static void t_the_bot_stays_while_a_post_is_under_way(ctest_t *test) {
    editorial_setup_audited audit;
    for (size_t index = 0; index < sizeof ACCOUNT_BUSY / sizeof ACCOUNT_BUSY[0]; index++) {
        const account_busy *row = &ACCOUNT_BUSY[index];
        bool goes = row->says == NULL;
        account_open(test, ACCOUNT_NONE);
        account_put_post(row);
        account_ask(test, ",\"enabled\":true");
        CHECK_EQ_U64(test, account_written(), goes ? EDITORIAL_ACCOUNT_TEST : ACCOUNT_NONE);
        CHECK(test, form_setup_bench_failed() != goes);
        CHECK(test, goes || strstr(form_setup_bench_reply(), row->says) != NULL);
        CHECK(test, (strstr(form_setup_bench_reply(), "call show with post_id=ab000000000000000000000000000000.\n") == NULL) == goes);
        CHECK(test, form_setup_bench_audit(&audit));
        CHECK_EQ_U64(test, audit.outcome, goes ? EDITORIAL_SETUP_OUTCOME_ALLOWED : EDITORIAL_SETUP_OUTCOME_REFUSED);
        account_ask(test, ",\"enabled\":false");
        CHECK(test, !form_setup_bench_failed());
    }
}

static void t_a_worker_is_refused(ctest_t *test) {
    static const char asks[] = "{\"kind\":\"test_account\",\"channel\":1,\"enabled\":true}";
    account_open(test, ACCOUNT_NONE);
    for (uint8_t caller = 4; caller <= 5; caller++) {
        CHECK_EQ_I64(test, form_setup_bench_call_as(caller, asks, 1u, 18u), EVTEST_OK);
        CHECK_EQ_U64(test, account_written(), ACCOUNT_NONE);
        CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_CALL_REPLY), 0);
        CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_SETUP_AUDITED), 0);
    }
}

CTEST_SUITE("form_setup_account",
            {"every_value_sets_what_it_says", t_every_value_sets_what_it_says},
            {"the_channel_and_the_person_are_checked", t_the_channel_and_the_person_are_checked},
            {"only_a_telegram_channel_has_a_test_bot", t_only_a_telegram_channel_has_a_test_bot},
            {"the_bot_stays_while_a_post_is_under_way", t_the_bot_stays_while_a_post_is_under_way},
            {"a_worker_is_refused", t_a_worker_is_refused})
