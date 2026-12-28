#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum {
    GOES_PACK_CHANNEL = 3,
    GOES_PACK_NOW = 1800000000,
    GOES_PACK_START = 1800172800,
    GOES_PACK_DUE = 1800086400,
    GOES_PACK_LIVE_KEY = 2,
    GOES_PACK_PAUSE_S = 3600,
    GOES_PACK_SOON_S = 600
};

static posting_content_state goes_pack_content;
static posting_alerts_state goes_pack_alerts;
static publications_channel goes_pack_channels[EDITORIAL_CHANNELS_MAX];
static goes_out_facts goes_pack_facts;
static goes_out_plan goes_pack_plan;
static const uint8_t GOES_PACK_POST[EDITORIAL_ID_BYTES] = {9};

static void goes_pack_set_channel(ctest_t *test) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {7};
    goes_pack_channels[GOES_PACK_CHANNEL - 1u] = (publications_channel){.channel = GOES_PACK_CHANNEL,
        .mode = EDITORIAL_MODE_API, .enabled = 1u, .has_desc = 1u};
    CHECK(test, posting_content_kit_event(&goes_pack_content, event_id, GOES_PACK_START));
    goes_pack_content.channels[GOES_PACK_CHANNEL - 1u].has_desc = 1u;
    goes_pack_content.channels[GOES_PACK_CHANNEL - 1u].desc = (editorial_channel_desc){
        .mode = EDITORIAL_MODE_API, .service = 1u, .enabled = 1u};
}

static void goes_pack_open(ctest_t *test) {
    static const posting_route_ids place = {.present = 1u, .count = 1u, .channel = GOES_PACK_CHANNEL,
                                            .items = {{.kind = 1u, .len = 14u, .value = "-1001234567890"}}};
    const editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = GOES_PACK_START,
                                         .revision = 2u, .text_bytes = 4u, .channel = GOES_PACK_CHANNEL,
                                         .brand = 1u, .lang = {'e', 'n'}};
    memset(&goes_pack_content, 0, sizeof goes_pack_content);
    memset(goes_pack_channels, 0, sizeof goes_pack_channels);
    posting_alerts_init(&goes_pack_alerts);
    posting_alerts_note_switch(&goes_pack_alerts, GOES_PACK_CHANNEL, true);
    goes_pack_alerts.keys[GOES_PACK_LIVE_KEY - 1u].state = POSTING_ALERTS_KEY_THERE;
    goes_pack_set_channel(test);
    CHECK(test, posting_route_take_ids(&goes_pack_content.places, &place));
    CHECK(test, posting_content_kit_post(&goes_pack_content, &fact, "Text"));
    CHECK(test, posting_content_kit_approve(&goes_pack_content, GOES_PACK_POST));
    goes_pack_content.posts[0].state = POSTING_BOOK_POST_SCHEDULED;
    goes_pack_content.pubs[0] = (posting_content_pub){.pub_id = {4}, .post_id = {9}, .revision = 1u,
        .channel = GOES_PACK_CHANNEL, .used = 1u, .mode = EDITORIAL_MODE_MANUAL,
        .state = POSTING_BOOK_PUB_DUE, .due_utc = GOES_PACK_DUE};
    goes_pack_facts = (goes_out_facts){.content = &goes_pack_content,
        .held = {.alerts = &goes_pack_alerts, .channels = goes_pack_channels, .now_utc = GOES_PACK_NOW}};
    goes_pack_plan = (goes_out_plan){.post_id = GOES_PACK_POST, .due_utc = GOES_PACK_DUE, .channel = GOES_PACK_CHANNEL};
}

static void goes_pack_check_held(ctest_t *test) {
    CHECK_EQ_U64(test, goes_out_as_things_stand(&goes_pack_facts, &goes_pack_plan), GOES_OUT_HANDED_OVER);
    CHECK_EQ_U64(test, goes_out_when_open(&goes_pack_facts, &goes_pack_plan), GOES_OUT_HANDED_OVER);
    CHECK_EQ_U64(test, goes_out_promise(&goes_pack_facts, &goes_pack_plan), GOES_OUT_SAY_NOT);
}

static void t_an_open_pack_of_an_older_text_holds_the_new_text(ctest_t *test) {
    goes_pack_open(test);
    goes_pack_check_held(test);
    CHECK_EQ_STR(test, goes_out_words(GOES_OUT_HANDED_OVER),
                 "the channel was set to be worked by hand before it left");
    CHECK(test, posting_out_way_is_free(&goes_pack_content, GOES_PACK_POST));
}

static void t_a_settled_pack_lets_the_new_text_go(ctest_t *test) {
    goes_pack_open(test);
    goes_pack_content.pubs[0].state = POSTING_BOOK_PUB_FAILED;
    CHECK_EQ_U64(test, goes_out_as_things_stand(&goes_pack_facts, &goes_pack_plan), GOES_OUT_BY_ITSELF);
    CHECK_EQ_U64(test, goes_out_promise(&goes_pack_facts, &goes_pack_plan), GOES_OUT_SAY_GOES);
    goes_pack_content.pubs[0].state = POSTING_BOOK_PUB_WAITS;
    goes_pack_content.pubs[0].wait_reason = POSTING_BOOK_WAIT_MANUAL;
    goes_pack_check_held(test);
}

static void t_the_switch_and_disabled_channel_do_not_hide_the_pack(ctest_t *test) {
    goes_pack_open(test);
    posting_alerts_note_switch(&goes_pack_alerts, GOES_PACK_CHANNEL, false);
    goes_pack_check_held(test);
    posting_alerts_note_switch(&goes_pack_alerts, GOES_PACK_CHANNEL, true);
    goes_pack_channels[GOES_PACK_CHANNEL - 1u].enabled = 0u;
    goes_pack_check_held(test);
}

static void t_a_pause_or_a_missing_key_does_not_promise_it(ctest_t *test) {
    goes_pack_open(test);
    goes_pack_plan.due_utc = GOES_PACK_NOW + GOES_PACK_SOON_S;
    posting_stops_pause(&goes_pack_alerts.stops, GOES_PACK_CHANNEL, (int64_t)GOES_PACK_NOW * 1000000, GOES_PACK_PAUSE_S);
    goes_pack_check_held(test);
    goes_pack_open(test);
    goes_pack_alerts.keys[GOES_PACK_LIVE_KEY - 1u].state = POSTING_ALERTS_KEY_MISSING;
    goes_pack_facts.keys_gone = goes_out_keys_gone(&goes_pack_alerts);
    goes_pack_check_held(test);
}

CTEST_SUITE("goes_out_pack",
            {"an_open_pack_of_an_older_text_holds_the_new_text", t_an_open_pack_of_an_older_text_holds_the_new_text},
            {"a_settled_pack_lets_the_new_text_go", t_a_settled_pack_lets_the_new_text_go},
            {"the_switch_and_disabled_channel_do_not_hide_the_pack", t_the_switch_and_disabled_channel_do_not_hide_the_pack},
            {"a_pause_or_a_missing_key_does_not_promise_it", t_a_pause_or_a_missing_key_does_not_promise_it})
