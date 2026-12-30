#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/tests/posting_sheet_kit.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    SHEET_ARGS = 320,
    SHEET_WITH_EVENT = 3,
    SHEET_BY_HAND = 2,
    SHEET_LATER_S = 3600,
    SHEET_LENGTH_S = 7200,
    SHEET_LONGER_S = 9000
};

enum { SHEET_STARTS = 1, SHEET_ENDS = 2, SHEET_BRAND = 3, SHEET_HIDDEN = 4, SHEET_OVER = 5 };

static const char SHEET_PAIR[] = ",\"content_hash\":\"%.64s\"";
static const char SHEET_PERIOD[] = "{\"from_utc\":1800000000,\"to_utc\":1801000000,\"items\":[{\"post_id\":"
                                   "\"10000000000000000000000000000029\",\"content_hash\":\"%.64s\"}]}";

static char sheet_hash[SHEET_KIT_HEX + 1];
static int64_t sheet_start_utc = APPROVAL_KIT_START;

const char *sheet_kit_hash(void) {
    return sheet_hash;
}

void sheet_kit_done(ctest_t *test, evstep_rc code) {
    posting_kit_i64(test, code, EVSTEP_DONE, __LINE__);
}

void sheet_kit_chat(ctest_t *test, uint8_t channel) {
    (void)channel;
    approval_kit_move_place(test);
}

void sheet_kit_bot(ctest_t *test, uint8_t channel) {
    const editorial_channel_account item = {.channel = channel, .account = EDITORIAL_ACCOUNT_TEST};
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_ACCOUNT, &item, sizeof item));
}

void sheet_kit_story(ctest_t *test, uint8_t channel) {
    sheet_kit_done(test, e2e_set_route_story(approval_kit_bench(), SHEET_KIT_ROUTE, channel, 1));
}

void sheet_kit_set_channel(ctest_t *test, uint8_t channel, e2e_chan_spec chan) {
    chan.channel = channel;
    chan.outcome_class = channel < SHEET_WITH_EVENT ? 2 : 1;
    sheet_kit_done(test, e2e_set_channel(approval_kit_bench(), &chan));
}

void sheet_kit_service(ctest_t *test, uint8_t channel) {
    sheet_kit_set_channel(test, channel, (e2e_chan_spec){.mode = 1, .service = channel == 1 ? 4 : 1, .flags = SHEET_KIT_CAN, .image_max = 4});
}

void sheet_kit_mode(ctest_t *test, uint8_t channel) {
    sheet_kit_set_channel(test, channel, (e2e_chan_spec){.mode = SHEET_BY_HAND, .service = channel, .flags = SHEET_KIT_CAN, .image_max = 4});
}

void sheet_kit_image(ctest_t *test, const char *url) {
    const e2e_image_spec row = {"poster", url};
    sheet_kit_done(test, e2e_seed_event_images(approval_kit_bench(), APPROVAL_KIT_EVENT, &row, 1));
}

void sheet_kit_picture(ctest_t *test, uint8_t channel) {
    (void)channel;
    sheet_kit_image(test, "https://media.example.test/other.jpg");
}

void sheet_kit_folder(ctest_t *test, uint8_t channel) {
    (void)channel;
    sheet_kit_done(test, e2e_set_image_base(approval_kit_bench(), "https://media.example.test/p"));
}

void sheet_kit_prefix(ctest_t *test, uint8_t channel) {
    sheet_kit_done(test, e2e_set_image_prefix(approval_kit_bench(), channel, "jpeg/*.jpeg"));
}

void sheet_kit_button(ctest_t *test, uint8_t channel) {
    (void)channel;
    approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
}

void sheet_kit_slug(ctest_t *test, uint8_t channel) {
    (void)channel;
    approval_kit_slug(test, "winter-show-01-16");
}

static void sheet_kit_calendar(ctest_t *test, uint8_t what) {
    int64_t start = what == SHEET_STARTS ? sheet_start_utc + SHEET_LATER_S : sheet_start_utc;
    int64_t length = what == SHEET_ENDS ? SHEET_LONGER_S : SHEET_LENGTH_S;
    calendar_event_set event = {.start_utc = start, .end_utc = start + length, .brand = what == SHEET_BRAND ? 2 : 1, .status = 1};
    if (what == SHEET_HIDDEN) event.status = 0;
    if (what == SHEET_OVER) event.status = 2;
    posting_bench_id(event.event_id, 0x20u, APPROVAL_KIT_EVENT);
    sheet_kit_done(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event));
}

void sheet_kit_starts_at(ctest_t *test, int64_t start_utc) {
    sheet_start_utc = start_utc;
    sheet_kit_calendar(test, 0);
}

void sheet_kit_hidden(ctest_t *test, uint8_t channel) {
    (void)channel;
    sheet_kit_calendar(test, SHEET_HIDDEN);
}

void sheet_kit_over(ctest_t *test, uint8_t channel) {
    (void)channel;
    sheet_kit_calendar(test, SHEET_OVER);
}

void sheet_kit_rhythm(ctest_t *test, uint8_t channel, uint8_t hour) {
    const editorial_rule_cadence_set rhythm = {.lead_s = 2u * 86400u, .max_per_day = 4, .channel = channel, .pref_hour = hour};
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm));
}

void sheet_kit_batch(ctest_t *test, uint8_t channel, uint8_t enabled) {
    const editorial_rule_week_batch rule = {.channel = channel, .enabled = enabled};
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule));
}

void posting_sheet_kit_start(ctest_t *test, uint8_t channel) {
    (void)channel;
    sheet_kit_calendar(test, SHEET_STARTS);
}

void sheet_kit_end(ctest_t *test, uint8_t channel) {
    (void)channel;
    sheet_kit_calendar(test, SHEET_ENDS);
}

void sheet_kit_brand(ctest_t *test, uint8_t channel) {
    (void)channel;
    sheet_kit_calendar(test, SHEET_BRAND);
}

void sheet_kit_title(ctest_t *test, uint8_t channel) {
    (void)channel;
    approval_kit_name(test, "Summer Show");
}

void sheet_kit_zone(ctest_t *test, uint8_t channel) {
    const editorial_rule_zone_set zone = {.std_offset_s = 3600, .dst_offset_s = 3600};
    (void)channel;
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone));
}

void sheet_kit_name(ctest_t *test, uint8_t channel) {
    static const char name[] = "Night room";
    const editorial_channel_set item = {.channel = channel, .mode = 1, .enabled = 1, .lang_count = 1, .name_bytes = sizeof name - 1u};
    unsigned char room[sizeof item + sizeof name];
    memcpy(room, &item, sizeof item);
    memcpy(room + sizeof item, name, sizeof name);
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room - 1u));
}

void sheet_kit_text(ctest_t *test, uint8_t channel) {
    (void)channel;
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\""), __LINE__);
}

void sheet_kit_event_gone(ctest_t *test, uint8_t channel) {
    (void)channel;
    approval_kit_remove_event(test);
}

bool sheet_kit_look(ctest_t *test, char *text) {
    static const char label[] = "content_hash: ";
    char *found;
    posting_kit_true(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""), __LINE__);
    (void)snprintf(text, SHEET_KIT_TEXT, "%s", approval_kit_reply());
    found = strstr(text, label);
    if (found == NULL || strlen(found) <= sizeof label + SHEET_KIT_HEX) return false;
    memcpy(sheet_hash, found + sizeof label - 1u, SHEET_KIT_HEX);
    memset(found + sizeof label - 1u, '-', SHEET_KIT_HEX);
    return true;
}

void sheet_kit_read(ctest_t *test, char *text) {
    posting_kit_true(test, sheet_kit_look(test, text), __LINE__);
}

bool sheet_kit_give_back(ctest_t *test, const char *hash, bool in_period) {
    char args[SHEET_ARGS];
    (void)snprintf(args, sizeof args, in_period ? SHEET_PERIOD : SHEET_PAIR, hash);
    if (in_period) return approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
    return approval_kit_post_tool(test, POSTING_TOOL_APPROVE, args);
}
