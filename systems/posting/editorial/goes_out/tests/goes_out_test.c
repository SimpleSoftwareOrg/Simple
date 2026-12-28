#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { GOES_CHANNEL = 3, GOES_NOW = 1800000000, GOES_START = 1800172800, GOES_DUE = 1800086400, GOES_LIVE_KEY = 2,
       GOES_TEST_KEY = 1, GOES_PAUSE_S = 3600, GOES_SOON_S = 600 };

static posting_content_state goes_content;
static posting_alerts_state goes_alerts;
static publications_channel goes_channels[EDITORIAL_CHANNELS_MAX];
static goes_out_facts goes_facts;
static goes_out_plan goes_plan;
static const uint8_t GOES_POST[EDITORIAL_ID_BYTES] = {9};

static void goes_open(ctest_t *test) {
    static const posting_route_ids place = {.present = 1u, .count = 1u, .channel = GOES_CHANNEL,
                                            .items = {{.kind = 1u, .len = 14u, .value = "-1001234567890"}}};
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {7};
    const editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = GOES_START, .revision = 1, .text_bytes = 4,
                                         .channel = GOES_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    memset(&goes_content, 0, sizeof goes_content);
    memset(goes_channels, 0, sizeof goes_channels);
    posting_alerts_init(&goes_alerts);
    posting_alerts_note_switch(&goes_alerts, GOES_CHANNEL, true);
    goes_channels[GOES_CHANNEL - 1] = (publications_channel){.channel = GOES_CHANNEL, .mode = EDITORIAL_MODE_API, .enabled = 1u, .has_desc = 1u};
    CHECK(test, posting_content_kit_event(&goes_content, event_id, GOES_START));
    goes_content.channels[GOES_CHANNEL - 1u].has_desc = 1u;
    goes_content.channels[GOES_CHANNEL - 1u].desc = (editorial_channel_desc){.mode = EDITORIAL_MODE_API, .service = 1u, .enabled = 1u};
    CHECK(test, posting_route_take_ids(&goes_content.places, &place));
    CHECK(test, posting_content_kit_post(&goes_content, &fact, "Text") && posting_content_kit_approve(&goes_content, GOES_POST));
    goes_facts = (goes_out_facts){.content = &goes_content, .held = {.alerts = &goes_alerts, .channels = goes_channels, .now_utc = GOES_NOW}};
    goes_plan = (goes_out_plan){.post_id = GOES_POST, .due_utc = GOES_DUE, .channel = GOES_CHANNEL};
}

static goes_out_why goes_now(void) {
    return goes_out_as_things_stand(&goes_facts, &goes_plan);
}

static void t_a_planned_post_goes_out(ctest_t *test) {
    goes_open(test);
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_BY_ITSELF);
}

static void t_the_channel_holds_it_and_lets_it_go(ctest_t *test) {
    goes_open(test);
    posting_alerts_note_switch(&goes_alerts, GOES_CHANNEL, false);
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_OFF);
    goes_channels[GOES_CHANNEL - 1].enabled = 0u;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_DISABLED);
    goes_channels[GOES_CHANNEL - 1].enabled = 1u;
    posting_alerts_note_switch(&goes_alerts, GOES_CHANNEL, true);
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_BY_ITSELF);
}

static void t_a_channel_without_an_address_gets_nothing(ctest_t *test) {
    goes_open(test);
    memset(goes_content.places.channel_route_ids, 0, sizeof goes_content.places.channel_route_ids);
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_NO_PLACE);
}

static void t_an_older_message_that_is_online_holds_it(ctest_t *test) {
    goes_open(test);
    goes_content.pubs[0] = (posting_content_pub){.pub_id = {3}, .post_id = {9}, .revision = 7u, .channel = GOES_CHANNEL, .used = 1u,
                                                 .mode = EDITORIAL_MODE_API, .state = POSTING_BOOK_PUB_LIVE};
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_OLD_ONLINE);
    goes_content.pubs[0].used = 0u;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_BY_ITSELF);
}

static void goes_open_a_correction(ctest_t *test) {
    goes_open(test);
    goes_content.channels[GOES_CHANNEL - 1u].desc.flags = EDITORIAL_CHAN_CAN_EDIT;
    goes_content.pubs[0] = (posting_content_pub){.pub_id = {3}, .post_id = {9}, .revision = 7u, .channel = GOES_CHANNEL, .used = 1u,
                                                 .mode = EDITORIAL_MODE_API, .state = POSTING_BOOK_PUB_LIVE};
    posting_content_kit_sent_here(&goes_content);
    CHECK(test, posting_content_kit_approve(&goes_content, GOES_POST));
    goes_content.pubs[1] = (posting_content_pub){.pub_id = {4}, .post_id = {9}, .revision = 1u, .channel = GOES_CHANNEL, .used = 1u,
                                                 .mode = EDITORIAL_MODE_API, .state = EDITORIAL_PUB_DUE_STATE};
}

typedef struct goes_own {
    posting_content_pub pub;
    posting_out_own own;
    goes_out_why why;
} goes_own;

static void t_only_a_correction_that_may_still_leave_is_promised(ctest_t *test) {
    static const goes_own cases[] = {
        {{.used = 0u}, POSTING_OUT_OWN_NONE, GOES_OUT_BY_ITSELF},
        {{.used = 1u, .state = EDITORIAL_PUB_DUE_STATE}, POSTING_OUT_OWN_OPEN, GOES_OUT_BY_ITSELF},
        {{.used = 1u, .state = EDITORIAL_PUB_DUE_STATE, .is_lost = 1u}, POSTING_OUT_OWN_WENT, GOES_OUT_OLD_ONLINE},
        {{.used = 1u, .state = EDITORIAL_PUB_DUE_STATE, .is_call_out = 1u}, POSTING_OUT_OWN_WENT, GOES_OUT_OLD_ONLINE},
        {{.used = 1u, .state = EDITORIAL_PUB_DUE_STATE, .change = POSTING_BOOK_CHANGE_UNSENT}, POSTING_OUT_OWN_UNSENT, GOES_OUT_OLD_ONLINE},
        {{.used = 1u, .state = EDITORIAL_PUB_LIVE_STATE}, POSTING_OUT_OWN_LIVE, GOES_OUT_OLD_ONLINE}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const goes_own *item = &cases[index];
        goes_open_a_correction(test);
        goes_content.pubs[1].used = item->pub.used;
        goes_content.pubs[1].state = item->pub.state;
        goes_content.pubs[1].change = item->pub.change;
        goes_content.pubs[1].is_lost = item->pub.is_lost;
        goes_content.pubs[1].is_call_out = item->pub.is_call_out;
        CHECK_EQ_U64(test, posting_out_text_of(&goes_content, GOES_POST).own, item->own);
        CHECK_EQ_U64(test, goes_now(), item->why);
        CHECK_EQ_U64(test, goes_out_promise(&goes_facts, &goes_plan) == GOES_OUT_SAY_NOT, item->why == GOES_OUT_OLD_ONLINE);
    }
}

static void t_a_pause_makes_it_later(ctest_t *test) {
    goes_open(test);
    posting_stops_pause(&goes_alerts.stops, GOES_CHANNEL, (int64_t)GOES_NOW * 1000000, GOES_PAUSE_S);
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_BY_ITSELF);
    CHECK_EQ_I64(test, goes_out_pause_end(&goes_facts, &goes_plan), 0);
    goes_plan.due_utc = GOES_NOW + GOES_PAUSE_S;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_BY_ITSELF);
    goes_plan.due_utc = GOES_NOW + GOES_SOON_S;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_LATER);
    CHECK_EQ_I64(test, goes_out_pause_end(&goes_facts, &goes_plan), GOES_NOW + GOES_PAUSE_S);
    goes_content.channels[GOES_CHANNEL - 1u].desc.text_max_chars = 3u;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_TOO_LONG);
}

static void t_a_pause_past_the_last_moment_loses_it(ctest_t *test) {
    goes_open(test);
    posting_stops_pause(&goes_alerts.stops, GOES_CHANNEL, (int64_t)GOES_NOW * 1000000, GOES_PAUSE_S);
    goes_plan.due_utc = GOES_NOW + GOES_SOON_S;
    goes_alerts.missed_limit_s = GOES_PAUSE_S - GOES_SOON_S;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_LATER);
    goes_alerts.missed_limit_s -= 1u;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_PAUSED);
    goes_alerts.missed_limit_s = 0u;
    goes_content.posts[0].event_start_utc = GOES_NOW + GOES_PAUSE_S;
    CHECK(test, goes_now() != GOES_OUT_PAUSED);
    goes_content.posts[0].event_start_utc -= 1;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_PAUSED);
    goes_facts.keys_gone = goes_out_key_bit(GOES_LIVE_KEY);
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_NO_KEY);
}

static void t_the_text_is_longer_than_the_channel_takes(ctest_t *test) {
    goes_open(test);
    goes_content.channels[GOES_CHANNEL - 1u].desc.text_max_chars = 4u;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_BY_ITSELF);
    goes_content.channels[GOES_CHANNEL - 1u].desc.text_max_chars = 3u;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_TOO_LONG);
}

static void t_only_the_key_of_its_own_bot_counts(ctest_t *test) {
    goes_open(test);
    goes_facts.keys_gone = goes_out_key_bit(GOES_TEST_KEY);
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_BY_ITSELF);
    goes_facts.keys_gone = goes_out_key_bit(GOES_LIVE_KEY);
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_NO_KEY);
    CHECK(test, posting_route_take_account(&goes_content.places, GOES_CHANNEL, POSTING_ROUTE_ACCOUNT_TEST));
    CHECK(test, goes_now() != GOES_OUT_NO_KEY);
    goes_content.channels[GOES_CHANNEL - 1u].desc.service = 4u;
    goes_facts.keys_gone = UINT32_MAX;
    CHECK(test, goes_now() != GOES_OUT_NO_KEY);
}

static void t_a_person_has_to_post_it(ctest_t *test) {
    goes_open(test);
    posting_alerts_note_switch(&goes_alerts, GOES_CHANNEL, false);
    goes_facts.keys_gone = UINT32_MAX;
    goes_channels[GOES_CHANNEL - 1].mode = EDITORIAL_MODE_MANUAL;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_BY_HAND);
    goes_channels[GOES_CHANNEL - 1].mode = EDITORIAL_MODE_DESK;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_AT_THE_DESK);
    goes_plan.is_quiet = 1u;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_QUIET_DAY);
}

static void t_a_lost_yes_a_quiet_day_and_an_unknown_post(ctest_t *test) {
    static const uint8_t unknown[EDITORIAL_ID_BYTES] = {8};
    goes_open(test);
    goes_plan.is_quiet = 1u;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_QUIET_DAY);
    goes_plan.is_quiet = 0u;
    goes_content.posts[0].has_approval = 0u;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_NO_YES);
    goes_plan.post_id = unknown;
    CHECK_EQ_U64(test, goes_now(), GOES_OUT_BY_ITSELF);
}

static void t_every_answer_but_the_first_has_words(ctest_t *test) {
    CHECK_EQ_STR(test, goes_out_words(GOES_OUT_BY_ITSELF), "");
    for (uint32_t why = GOES_OUT_DISABLED; why < GOES_OUT_WHYS; why++) {
        CHECK(test, goes_out_words(why)[0] != '\0');
        for (uint32_t other = 0; other < why; other++) CHECK(test, strcmp(goes_out_words(why), goes_out_words(other)) != 0);
    }
    CHECK_EQ_STR(test, goes_out_words(GOES_OUT_WHYS), "");
    CHECK_EQ_U64(test, goes_out_key_bit(0u) | goes_out_key_bit(33u), 0u);
}

CTEST_SUITE("goes_out", {"a_planned_post_goes_out", t_a_planned_post_goes_out},
            {"the_channel_holds_it_and_lets_it_go", t_the_channel_holds_it_and_lets_it_go},
            {"a_channel_without_an_address_gets_nothing", t_a_channel_without_an_address_gets_nothing},
            {"an_older_message_that_is_online_holds_it", t_an_older_message_that_is_online_holds_it},
            {"only_a_correction_that_may_still_leave_is_promised", t_only_a_correction_that_may_still_leave_is_promised},
            {"a_pause_makes_it_later", t_a_pause_makes_it_later},
            {"a_pause_past_the_last_moment_loses_it", t_a_pause_past_the_last_moment_loses_it},
            {"the_text_is_longer_than_the_channel_takes", t_the_text_is_longer_than_the_channel_takes},
            {"only_the_key_of_its_own_bot_counts", t_only_the_key_of_its_own_bot_counts},
            {"a_person_has_to_post_it", t_a_person_has_to_post_it},
            {"a_lost_yes_a_quiet_day_and_an_unknown_post", t_a_lost_yes_a_quiet_day_and_an_unknown_post},
            {"every_answer_but_the_first_has_words", t_every_answer_but_the_first_has_words})
