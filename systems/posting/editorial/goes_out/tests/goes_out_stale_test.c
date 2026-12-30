#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum {
    STALE_CHANNEL = 3,
    STALE_NOW = 1800000000,
    STALE_START = 1800172800,
    STALE_DUE = 1800086400,
    STALE_MOVE_S = 3600
};

static const uint8_t STALE_POST[EDITORIAL_ID_BYTES] = {9};
static const uint8_t STALE_EVENT[EDITORIAL_ID_BYTES] = {7};

static posting_content_state stale_content;
static posting_alerts_state stale_alerts;
static publications_channel stale_channels[EDITORIAL_CHANNELS_MAX];
static goes_out_facts stale_facts;
static goes_out_plan stale_plan;

static void stale_open(ctest_t *test) {
    static const posting_route_ids place = {.present = 1u, .count = 1u, .channel = STALE_CHANNEL,
                                            .items = {{.kind = 1u, .len = 14u, .value = "-1001234567890"}}};
    const editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = STALE_START,
                                         .revision = 1u, .text_bytes = 4u, .channel = STALE_CHANNEL,
                                         .brand = 1u, .lang = {'e', 'n'}};
    memset(&stale_content, 0, sizeof stale_content);
    memset(stale_channels, 0, sizeof stale_channels);
    posting_alerts_init(&stale_alerts);
    posting_alerts_note_switch(&stale_alerts, STALE_CHANNEL, true);
    stale_channels[STALE_CHANNEL - 1u] = (publications_channel){
        .channel = STALE_CHANNEL, .mode = EDITORIAL_MODE_API, .enabled = 1u, .has_desc = 1u};
    CHECK(test, posting_content_kit_event(&stale_content, STALE_EVENT, STALE_START));
    stale_content.channels[STALE_CHANNEL - 1u].has_desc = 1u;
    stale_content.channels[STALE_CHANNEL - 1u].desc = (editorial_channel_desc){
        .mode = EDITORIAL_MODE_API, .service = 1u, .enabled = 1u};
    CHECK(test, posting_route_take_ids(&stale_content.places, &place));
    CHECK(test, posting_content_kit_post(&stale_content, &fact, "Text"));
    CHECK(test, posting_content_kit_approve(&stale_content, STALE_POST));
    stale_facts = (goes_out_facts){.content = &stale_content,
        .held = {.alerts = &stale_alerts, .channels = stale_channels, .now_utc = STALE_NOW}};
    stale_plan = (goes_out_plan){.post_id = STALE_POST, .due_utc = STALE_DUE, .channel = STALE_CHANNEL};
}

static void t_a_current_approval_is_not_stale(ctest_t *test) {
    bool is_change = true;
    stale_open(test);
    CHECK(test, !goes_out_approval_is_stale(&stale_facts, &stale_plan, &is_change));
    CHECK(test, !is_change);
    CHECK(test, !goes_out_approval_is_stale(NULL, &stale_plan, &is_change));
    CHECK(test, !goes_out_approval_is_stale(&stale_facts, NULL, &is_change));
}

static void t_an_approval_after_the_event_moved_is_stale(ctest_t *test) {
    bool is_change = true;
    stale_open(test);
    stale_content.events[0].start_utc += STALE_MOVE_S;
    CHECK(test, goes_out_approval_is_stale(&stale_facts, &stale_plan, &is_change));
    CHECK(test, !is_change);
    CHECK(test, goes_out_approval_is_stale(&stale_facts, &stale_plan, NULL));
}

CTEST_SUITE("goes_out_stale",
            {"a_current_approval_is_not_stale", t_a_current_approval_is_not_stale},
            {"an_approval_after_the_event_moved_is_stale", t_an_approval_after_the_event_moved_is_stale})
