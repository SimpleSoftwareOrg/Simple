#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum {
    PROMISE_CHANNEL = 3,
    PROMISE_NOW = 1800000000,
    PROMISE_START = 1800172800,
    PROMISE_DUE = 1800086400,
    PROMISE_TEST_KEY = 1,
    PROMISE_LIVE_KEY = 2,
    PROMISE_STAFF_KEY = 3,
    PROMISE_PAUSE_S = 3600,
    PROMISE_SOON_S = 600,
    PROMISE_KEYS = 4
};

static const goes_out_say PROMISE_TABLE[GOES_OUT_WHYS][PROMISE_KEYS] = {
    [GOES_OUT_BY_ITSELF] = {GOES_OUT_SAY_PLANNED, GOES_OUT_SAY_GOES, GOES_OUT_SAY_NOT, GOES_OUT_SAY_GOES},
    [GOES_OUT_DISABLED] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_OFF] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_STOPPED] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_NO_PLACE] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_OLD_ONLINE] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_QUIET_DAY] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_PAUSED] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_NO_YES] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_TOO_LONG] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_NO_KEY] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_BY_HAND] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_AT_THE_DESK] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_LATER] = {GOES_OUT_SAY_PLANNED, GOES_OUT_SAY_GOES, GOES_OUT_SAY_NOT, GOES_OUT_SAY_GOES},
    [GOES_OUT_NOT_ALLOWED] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT},
    [GOES_OUT_HANDED_OVER] = {GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT, GOES_OUT_SAY_NOT}
};

static posting_content_state promise_content;
static posting_alerts_state promise_alerts;
static publications_channel promise_channels[EDITORIAL_CHANNELS_MAX];
static goes_out_facts promise_facts;
static goes_out_plan promise_plan;
static const uint8_t PROMISE_POST[EDITORIAL_ID_BYTES] = {9};

static void promise_open(ctest_t *test) {
    static const posting_route_ids place = {.present = 1u, .count = 1u, .channel = PROMISE_CHANNEL,
                                            .items = {{.kind = 1u, .len = 14u, .value = "-1001234567890"}}};
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {7};
    const editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = PROMISE_START,
                                         .revision = 1, .text_bytes = 4, .channel = PROMISE_CHANNEL,
                                         .brand = 1, .lang = {'e', 'n'}};
    memset(&promise_content, 0, sizeof promise_content);
    memset(promise_channels, 0, sizeof promise_channels);
    posting_alerts_init(&promise_alerts);
    posting_alerts_note_switch(&promise_alerts, PROMISE_CHANNEL, true);
    promise_channels[PROMISE_CHANNEL - 1] = (publications_channel){.channel = PROMISE_CHANNEL, .mode = EDITORIAL_MODE_API,
                                                                   .enabled = 1u, .has_desc = 1u};
    CHECK(test, posting_content_kit_event(&promise_content, event_id, PROMISE_START));
    promise_content.channels[PROMISE_CHANNEL - 1u].has_desc = 1u;
    promise_content.channels[PROMISE_CHANNEL - 1u].desc = (editorial_channel_desc){.mode = EDITORIAL_MODE_API,
                                                                                   .service = 1u, .enabled = 1u};
    CHECK(test, posting_route_take_ids(&promise_content.places, &place));
    CHECK(test, posting_content_kit_post(&promise_content, &fact, "Text"));
    CHECK(test, posting_content_kit_approve(&promise_content, PROMISE_POST));
    promise_facts = (goes_out_facts){.content = &promise_content,
                                     .held = {.alerts = &promise_alerts, .channels = promise_channels,
                                              .now_utc = PROMISE_NOW}};
    promise_plan = (goes_out_plan){.post_id = PROMISE_POST, .due_utc = PROMISE_DUE, .channel = PROMISE_CHANNEL};
}

static void promise_set_key_state(uint32_t number, posting_alerts_key_state key_state) {
    promise_alerts.keys[number - 1u].state = (uint8_t)key_state;
}

static void promise_apply_key(goes_out_key key) {
    promise_content.channels[PROMISE_CHANNEL - 1u].desc.mode = key == GOES_OUT_KEY_NOT_NEEDED ? EDITORIAL_MODE_MANUAL : EDITORIAL_MODE_API;
    if (key == GOES_OUT_KEY_THERE) promise_set_key_state(PROMISE_LIVE_KEY, POSTING_ALERTS_KEY_THERE);
    if (key == GOES_OUT_KEY_MISSING) promise_set_key_state(PROMISE_LIVE_KEY, POSTING_ALERTS_KEY_MISSING);
    if (key == GOES_OUT_KEY_UNKNOWN) promise_set_key_state(PROMISE_LIVE_KEY, POSTING_ALERTS_KEY_UNKNOWN);
}

static void promise_apply_why_first(goes_out_why why) {
    if (why == GOES_OUT_DISABLED) promise_channels[PROMISE_CHANNEL - 1u].enabled = 0u;
    if (why == GOES_OUT_OFF) posting_alerts_note_switch(&promise_alerts, PROMISE_CHANNEL, false);
    if (why == GOES_OUT_STOPPED) {
        uint8_t subject[EDITORIAL_ID_BYTES];
        posting_alert_raise_req req;
        posting_alerts_channel_id(PROMISE_CHANNEL, subject);
        req = (posting_alert_raise_req){.subject = subject, .time_us = (int64_t)PROMISE_NOW * 1000000,
                                        .kind = POSTING_ALERT_CHANNEL_HALTED, .channel = PROMISE_CHANNEL, .reason = 1u};
        posting_alerts_raise(&promise_alerts, &req);
    }
    if (why == GOES_OUT_NO_PLACE) memset(promise_content.places.channel_route_ids, 0,
                                         sizeof promise_content.places.channel_route_ids);
    if (why == GOES_OUT_OLD_ONLINE) {
        promise_content.pubs[0] = (posting_content_pub){.pub_id = {3}, .post_id = {9}, .revision = 7u,
                                                        .channel = PROMISE_CHANNEL, .used = 1u,
                                                        .mode = EDITORIAL_MODE_API, .state = POSTING_BOOK_PUB_LIVE};
    }
    if (why == GOES_OUT_QUIET_DAY) promise_plan.is_quiet = 1u;
}

static bool promise_refuses(const void *rules, core_str_t text, uint8_t channel) {
    return rules == &promise_content && channel == PROMISE_CHANNEL && text.len == 4u && memcmp(text.ptr, "Text", 4u) == 0;
}

static void promise_forbid_the_text(void) {
    promise_facts.rules = &promise_content;
    promise_facts.refuses = promise_refuses;
}

static void promise_apply_why_second(goes_out_why why) {
    if (why == GOES_OUT_NOT_ALLOWED) promise_forbid_the_text();
    if (why == GOES_OUT_PAUSED) {
        posting_stops_pause(&promise_alerts.stops, PROMISE_CHANNEL, (int64_t)PROMISE_NOW * 1000000, PROMISE_PAUSE_S);
        promise_plan.due_utc = PROMISE_NOW + PROMISE_SOON_S;
        promise_alerts.missed_limit_s = PROMISE_SOON_S;
    }
    if (why == GOES_OUT_NO_YES) promise_content.posts[0].has_approval = 0u;
    if (why == GOES_OUT_TOO_LONG) promise_content.channels[PROMISE_CHANNEL - 1u].desc.text_max_chars = 3u;
    if (why == GOES_OUT_NO_KEY) promise_facts.keys_gone = goes_out_key_bit(PROMISE_LIVE_KEY);
    if (why == GOES_OUT_BY_HAND) promise_channels[PROMISE_CHANNEL - 1u].mode = EDITORIAL_MODE_MANUAL;
    if (why == GOES_OUT_AT_THE_DESK) promise_channels[PROMISE_CHANNEL - 1u].mode = EDITORIAL_MODE_DESK;
    if (why == GOES_OUT_HANDED_OVER) {
        promise_content.pubs[0] = (posting_content_pub){.pub_id = {4}, .post_id = {9}, .revision = 1u,
                                                        .channel = PROMISE_CHANNEL, .used = 1u, .is_handed = 1u,
                                                        .mode = EDITORIAL_MODE_API, .state = POSTING_BOOK_PUB_DUE};
    }
    if (why == GOES_OUT_LATER) {
        posting_stops_pause(&promise_alerts.stops, PROMISE_CHANNEL, (int64_t)PROMISE_NOW * 1000000, PROMISE_PAUSE_S);
        promise_plan.due_utc = PROMISE_NOW + PROMISE_SOON_S;
    }
}

static goes_out_why promise_once_open(uint32_t why) {
    if (why == GOES_OUT_DISABLED || why == GOES_OUT_OFF || why == GOES_OUT_STOPPED || why == GOES_OUT_PAUSED) return GOES_OUT_BY_ITSELF;
    return why == GOES_OUT_NO_KEY || why == GOES_OUT_LATER ? GOES_OUT_BY_ITSELF : why;
}

static void t_what_a_channel_holds_back_is_asked_again_as_if_it_ran(ctest_t *test) {
    for (uint32_t why = 0u; why < GOES_OUT_WHYS; why++) {
        if (why == GOES_OUT_BY_HAND || why == GOES_OUT_AT_THE_DESK) continue;
        promise_open(test);
        promise_apply_why_first((goes_out_why)why);
        promise_apply_why_second((goes_out_why)why);
        CHECK_EQ_U64(test, goes_out_when_open(&promise_facts, &promise_plan), promise_once_open(why));
        posting_alerts_note_switch(&promise_alerts, PROMISE_CHANNEL, false);
        promise_facts.keys_gone = goes_out_key_bit(PROMISE_LIVE_KEY);
        CHECK_EQ_U64(test, goes_out_when_open(&promise_facts, &promise_plan), promise_once_open(why));
    }
}

static void t_promise_matches_full_table(ctest_t *test) {
    for (uint32_t why = 0u; why < GOES_OUT_WHYS; why++) {
        for (uint32_t key = 0u; key < PROMISE_KEYS; key++) {
            goes_out_key seen_key;
            goes_out_why seen_why;
            promise_open(test);
            promise_apply_key((goes_out_key)key);
            promise_apply_why_first((goes_out_why)why);
            promise_apply_why_second((goes_out_why)why);
            seen_key = goes_out_key_of(&promise_facts, PROMISE_CHANNEL);
            seen_why = goes_out_as_things_stand(&promise_facts, &promise_plan);
            if (why == GOES_OUT_NO_PLACE && key == GOES_OUT_KEY_NOT_NEEDED) {
                CHECK_EQ_U64(test, seen_key, GOES_OUT_KEY_NOT_NEEDED);
                CHECK_EQ_U64(test, goes_out_promise(&promise_facts, &promise_plan), GOES_OUT_SAY_GOES);
                continue;
            }
            if (why == GOES_OUT_BY_HAND || why == GOES_OUT_AT_THE_DESK) {
                CHECK_EQ_U64(test, seen_key, GOES_OUT_KEY_NOT_NEEDED);
            } else {
                CHECK_EQ_U64(test, seen_key, key);
            }
            CHECK_EQ_U64(test, seen_why, why);
            CHECK_EQ_U64(test, goes_out_promise(&promise_facts, &promise_plan), PROMISE_TABLE[why][key]);
        }
    }
}

static void t_a_text_the_rules_refuse_is_not_for_a_person_either(ctest_t *test) {
    static const uint8_t MODES[] = {EDITORIAL_MODE_MANUAL, EDITORIAL_MODE_DESK};
    for (size_t index = 0; index < sizeof MODES; index++) {
        promise_open(test);
        promise_channels[PROMISE_CHANNEL - 1u].mode = MODES[index];
        promise_forbid_the_text();
        CHECK_EQ_U64(test, goes_out_as_things_stand(&promise_facts, &promise_plan), GOES_OUT_NOT_ALLOWED);
        CHECK_EQ_U64(test, goes_out_promise(&promise_facts, &promise_plan), GOES_OUT_SAY_NOT);
    }
}

static void t_key_of_distinguishes_live_test_and_not_needed(ctest_t *test) {
    promise_open(test);
    promise_set_key_state(PROMISE_LIVE_KEY, POSTING_ALERTS_KEY_MISSING);
    promise_set_key_state(PROMISE_TEST_KEY, POSTING_ALERTS_KEY_THERE);
    promise_set_key_state(PROMISE_STAFF_KEY, POSTING_ALERTS_KEY_MISSING);
    CHECK_EQ_U64(test, goes_out_key_of(&promise_facts, PROMISE_CHANNEL), GOES_OUT_KEY_MISSING);
    CHECK(test, posting_route_take_account(&promise_content.places, PROMISE_CHANNEL, POSTING_ROUTE_ACCOUNT_TEST));
    CHECK_EQ_U64(test, goes_out_key_of(&promise_facts, PROMISE_CHANNEL), GOES_OUT_KEY_THERE);
    promise_set_key_state(PROMISE_TEST_KEY, POSTING_ALERTS_KEY_UNKNOWN);
    CHECK_EQ_U64(test, goes_out_key_of(&promise_facts, PROMISE_CHANNEL), GOES_OUT_KEY_UNKNOWN);
    promise_content.channels[PROMISE_CHANNEL - 1u].has_desc = 0u;
    CHECK_EQ_U64(test, goes_out_key_of(&promise_facts, PROMISE_CHANNEL), GOES_OUT_KEY_NOT_NEEDED);
    CHECK_EQ_U64(test, goes_out_key_of(&promise_facts, 0u), GOES_OUT_KEY_NOT_NEEDED);
    CHECK_EQ_U64(test, goes_out_key_of(&promise_facts, 17u), GOES_OUT_KEY_NOT_NEEDED);
    CHECK_EQ_U64(test, goes_out_key_of(NULL, PROMISE_CHANNEL), GOES_OUT_KEY_UNKNOWN);
    promise_facts.held.alerts = NULL;
    promise_content.channels[PROMISE_CHANNEL - 1u].has_desc = 1u;
    CHECK_EQ_U64(test, goes_out_key_of(&promise_facts, PROMISE_CHANNEL), GOES_OUT_KEY_UNKNOWN);
}

static void t_no_key_book_holds_the_keys_of_the_other_services(ctest_t *test) {
    for (uint8_t service = 2u; service <= 6u; service++) {
        promise_open(test);
        promise_content.channels[PROMISE_CHANNEL - 1u].desc.service = service;
        promise_set_key_state(PROMISE_LIVE_KEY, POSTING_ALERTS_KEY_THERE);
        CHECK_EQ_U64(test, goes_out_key_of(&promise_facts, PROMISE_CHANNEL), GOES_OUT_KEY_UNKNOWN);
        CHECK(test, goes_out_promise(&promise_facts, &promise_plan) != GOES_OUT_SAY_GOES);
        promise_channels[PROMISE_CHANNEL - 1u].mode = EDITORIAL_MODE_MANUAL;
        CHECK_EQ_U64(test, goes_out_key_of(&promise_facts, PROMISE_CHANNEL), GOES_OUT_KEY_NOT_NEEDED);
    }
}

static void t_keys_gone_sets_only_missing_live_and_test(ctest_t *test) {
    promise_open(test);
    CHECK_EQ_U64(test, goes_out_keys_gone(NULL), 0u);
    CHECK_EQ_U64(test, goes_out_keys_gone(&promise_alerts), 0u);
    promise_set_key_state(PROMISE_STAFF_KEY, POSTING_ALERTS_KEY_MISSING);
    CHECK_EQ_U64(test, goes_out_keys_gone(&promise_alerts), 0u);
    promise_set_key_state(PROMISE_TEST_KEY, POSTING_ALERTS_KEY_THERE);
    promise_set_key_state(PROMISE_LIVE_KEY, POSTING_ALERTS_KEY_UNKNOWN);
    CHECK_EQ_U64(test, goes_out_keys_gone(&promise_alerts), 0u);
    promise_set_key_state(PROMISE_TEST_KEY, POSTING_ALERTS_KEY_MISSING);
    CHECK_EQ_U64(test, goes_out_keys_gone(&promise_alerts), 1u);
    promise_set_key_state(PROMISE_LIVE_KEY, POSTING_ALERTS_KEY_MISSING);
    CHECK_EQ_U64(test, goes_out_keys_gone(&promise_alerts), 3u);
    promise_set_key_state(PROMISE_TEST_KEY, POSTING_ALERTS_KEY_THERE);
    CHECK_EQ_U64(test, goes_out_keys_gone(&promise_alerts), 2u);
}

static void t_staff_key_changes_nothing_for_a_post(ctest_t *test) {
    promise_open(test);
    promise_set_key_state(PROMISE_LIVE_KEY, POSTING_ALERTS_KEY_THERE);
    promise_set_key_state(PROMISE_STAFF_KEY, POSTING_ALERTS_KEY_MISSING);
    promise_facts.keys_gone = goes_out_keys_gone(&promise_alerts);
    CHECK_EQ_U64(test, goes_out_key_of(&promise_facts, PROMISE_CHANNEL), GOES_OUT_KEY_THERE);
    CHECK_EQ_U64(test, goes_out_as_things_stand(&promise_facts, &promise_plan), GOES_OUT_BY_ITSELF);
    CHECK_EQ_U64(test, goes_out_promise(&promise_facts, &promise_plan), GOES_OUT_SAY_GOES);
}

static void t_missing_key_with_empty_keys_gone_still_says_not(ctest_t *test) {
    promise_open(test);
    promise_set_key_state(PROMISE_LIVE_KEY, POSTING_ALERTS_KEY_MISSING);
    promise_facts.keys_gone = 0u;
    CHECK_EQ_U64(test, goes_out_as_things_stand(&promise_facts, &promise_plan), GOES_OUT_BY_ITSELF);
    CHECK_EQ_U64(test, goes_out_promise(&promise_facts, &promise_plan), GOES_OUT_SAY_NOT);
}

CTEST_SUITE("goes_out_promise",
            {"what_a_channel_holds_back_is_asked_again_as_if_it_ran", t_what_a_channel_holds_back_is_asked_again_as_if_it_ran},
            {"promise_matches_full_table", t_promise_matches_full_table},
            {"a_text_the_rules_refuse_is_not_for_a_person_either", t_a_text_the_rules_refuse_is_not_for_a_person_either},
            {"key_of_distinguishes_live_test_and_not_needed", t_key_of_distinguishes_live_test_and_not_needed},
            {"no_key_book_holds_the_keys_of_the_other_services", t_no_key_book_holds_the_keys_of_the_other_services},
            {"keys_gone_sets_only_missing_live_and_test", t_keys_gone_sets_only_missing_live_and_test},
            {"staff_key_changes_nothing_for_a_post", t_staff_key_changes_nothing_for_a_post},
            {"missing_key_with_empty_keys_gone_still_says_not", t_missing_key_with_empty_keys_gone_still_says_not})
