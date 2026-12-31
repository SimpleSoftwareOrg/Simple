#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_sheet_kit.h"

enum {
    SHEET_CHANNELS = 5,
    SHEET_SHORT_NUMBER = 3,
    SHEET_CANCELLED = 3,
    SHEET_SOON = POSTING_BENCH_START_UTC + 600,
    SHEET_LATER_S = 3600
};

typedef struct sheet_row {
    void (*change)(ctest_t *test, uint8_t channel);
    const char *said;
    uint8_t is_read;
    uint8_t reserved[7];
} sheet_row;

static const char SHEET_PLACE[] = "the destination changed since this post was shown. Ask an owner if you did not expect it. Then call show";
static const char SHEET_WORDS[] = "Call show, read it, and approve with the hash it gives.";
static const char SHEET_JPG[] = "https://media.example.test/poster.jpg";
static const char SHEET_WEBP[] = "https://media.example.test/poster.webp";

static const char SHEET_LIVE[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static char sheet_before[SHEET_KIT_TEXT];
static char sheet_after[SHEET_KIT_TEXT];

static const sheet_row SHEET_ROWS[] = {
    {.change = sheet_kit_chat, .said = SHEET_PLACE, .is_read = 1},
    {.change = sheet_kit_bot, .said = SHEET_PLACE, .is_read = 1},
    {.change = sheet_kit_story, .said = SHEET_PLACE, .is_read = 1},
    {.change = sheet_kit_service, .said = "Refused: ", .is_read = 1},
    {.change = sheet_kit_brand, .said = SHEET_PLACE, .is_read = 1},
    {.change = sheet_kit_picture, .said = SHEET_WORDS, .is_read = 1},
    {.change = sheet_kit_folder, .said = "Not approved: a picture has no address", .is_read = 1},
    {.change = sheet_kit_prefix, .said = SHEET_WORDS, .is_read = 1},
    {.change = sheet_kit_button, .said = SHEET_WORDS, .is_read = 1},
    {.change = sheet_kit_slug, .said = SHEET_WORDS, .is_read = 1},
    {.change = posting_sheet_kit_start, .said = "Not approved: the event was moved", .is_read = 1},
    {.change = sheet_kit_end, .said = SHEET_WORDS, .is_read = 1},
    {.change = sheet_kit_title, .said = SHEET_WORDS, .is_read = 1},
    {.change = sheet_kit_zone, .said = SHEET_WORDS, .is_read = 1},
    {.change = sheet_kit_text, .said = SHEET_WORDS, .is_read = 1},
    {.change = sheet_kit_event_gone, .said = "Not approved: the event is no longer in the calendar. Nothing goes out for it.", .is_read = 1},
};

static void sheet_open(ctest_t *test, uint8_t channel, const char *picture) {
    approval_kit_open(test, channel, SHEET_KIT_CAN);
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, channel, "en"));
    sheet_kit_image(test, picture);
    approval_kit_draft(test, channel);
    sheet_kit_read(test, sheet_before);
}

static bool sheet_says(const sheet_row *row, bool in_period) {
    if (in_period && row->said != SHEET_PLACE && row->said != SHEET_WORDS) return approval_kit_says(" refused: ");
    return approval_kit_says(row->said);
}

static bool sheet_reads(const sheet_row *row, uint8_t channel) {
    return row->is_read != 0 && (row->change != sheet_kit_chat || channel != SHEET_SHORT_NUMBER);
}

static void sheet_row_holds(ctest_t *test, const sheet_row *row, uint8_t channel, bool in_period) {
    char old[SHEET_KIT_HEX + 1] = {0};
    sheet_open(test, channel, row->change == sheet_kit_prefix ? SHEET_WEBP : SHEET_JPG);
    memcpy(old, sheet_kit_hash(), SHEET_KIT_HEX);
    row->change(test, channel);
    sheet_kit_read(test, sheet_after);
    CHECK(test, (strcmp(sheet_before, sheet_after) != 0) == sheet_reads(row, channel));
    CHECK(test, memcmp(old, sheet_kit_hash(), SHEET_KIT_HEX) != 0);
    CHECK(test, !sheet_kit_give_back(test, old, in_period));
    CHECK(test, sheet_says(row, in_period));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
}

static void sheet_rows_hold(ctest_t *test, bool in_period) {
    for (uint8_t channel = 1; channel <= SHEET_CHANNELS; channel++) {
        for (size_t index = 0; index < sizeof SHEET_ROWS / sizeof SHEET_ROWS[0]; index++) {
            if (channel == 2 && SHEET_ROWS[index].change == sheet_kit_prefix) continue;
            sheet_row_holds(test, &SHEET_ROWS[index], channel, in_period);
        }
    }
}

static void t_a_sheet_that_reads_otherwise_now_approves_nothing(ctest_t *test) {
    sheet_rows_hold(test, false);
}

static void t_nor_does_it_in_a_period(ctest_t *test) {
    sheet_rows_hold(test, true);
}

static void t_the_sheet_shown_after_the_change_approves(ctest_t *test) {
    for (uint8_t channel = 1; channel <= SHEET_CHANNELS; channel++) {
        for (uint32_t in_period = 0; in_period < 2u; in_period++) {
            sheet_open(test, channel, SHEET_JPG);
            sheet_kit_chat(test, channel);
            CHECK(test, !sheet_kit_give_back(test, sheet_kit_hash(), in_period != 0));
            sheet_kit_read(test, sheet_after);
            CHECK(test, sheet_kit_give_back(test, sheet_kit_hash(), in_period != 0));
            CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        }
    }
}

static void t_a_new_text_of_a_live_post_holds_to_its_place_too(ctest_t *test) {
    char old[SHEET_KIT_HEX + 1] = {0};
    approval_kit_open(test, 1, EDITORIAL_CHAN_CAN_EDIT);
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, 1, "en"));
    approval_kit_schedule(test, 1, SHEET_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, SHEET_LIVE);
    approval_kit_event(test, APPROVAL_KIT_START, SHEET_CANCELLED);
    sheet_kit_text(test, 1);
    sheet_kit_read(test, sheet_before);
    CHECK(test, strstr(sheet_before, "place: changes the post that is live") != NULL);
    memcpy(old, sheet_kit_hash(), SHEET_KIT_HEX);
    sheet_kit_chat(test, 1);
    CHECK(test, !sheet_kit_give_back(test, old, false));
    CHECK(test, approval_kit_says(SHEET_PLACE));
    sheet_kit_read(test, sheet_after);
    CHECK(test, strstr(sheet_after, "this channel has another destination since then") != NULL);
    CHECK(test, sheet_kit_give_back(test, sheet_kit_hash(), false));
}

static void sheet_moved_live(ctest_t *test, uint16_t flags, const char *place, char old[SHEET_KIT_HEX + 1]) {
    approval_kit_open(test, 1, flags);
    sheet_kit_done(test, e2e_set_route(approval_kit_bench(), SHEET_KIT_ROUTE, 1, "en"));
    approval_kit_schedule(test, 1, SHEET_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, SHEET_LIVE);
    approval_kit_event(test, APPROVAL_KIT_START + SHEET_LATER_S, 1);
    approval_kit_run_to_call(test);
    sheet_kit_read(test, sheet_before);
    CHECK(test, strstr(sheet_before, place) != NULL);
    memcpy(old, sheet_kit_hash(), SHEET_KIT_HEX);
}

static void t_a_sheet_that_said_change_never_sends_and_the_other_way_round(ctest_t *test) {
    static const uint16_t rights[2][2] = {{SHEET_KIT_CAN, EDITORIAL_CHAN_CAN_DELETE}, {0, SHEET_KIT_CAN}};
    static const char *const places[2] = {"place: changes the post that is live\n", "place: is not sent while the old post is online"};
    for (uint32_t row = 0; row < 2u; row++) {
        char old[SHEET_KIT_HEX + 1] = {0};
        uint64_t calls;
        sheet_moved_live(test, rights[row][0], places[row], old);
        calls = approval_kit_calls();
        sheet_kit_set_channel(test, 1, (e2e_chan_spec){.mode = 1, .service = 1, .flags = rights[row][1], .image_max = 4});
        CHECK(test, !sheet_kit_give_back(test, old, false));
        CHECK(test, approval_kit_says(SHEET_WORDS));
        CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), calls);
    }
}

static void sheet_live_bot(ctest_t *test) {
    const editorial_channel_account item = {.channel = 1, .account = EDITORIAL_ACCOUNT_LIVE};
    sheet_kit_done(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_ACCOUNT, &item, sizeof item));
}

static void sheet_refused_with(ctest_t *test, const char *old, const char *words) {
    for (uint32_t in_period = 0; in_period < 2u; in_period++) {
        CHECK(test, !sheet_kit_give_back(test, old, in_period != 0));
        CHECK(test, approval_kit_says(SHEET_PLACE));
        CHECK(test, approval_kit_says(words));
        CHECK(test, !approval_kit_says("998887776") && !approval_kit_says("556667778"));
    }
}

static void t_from_the_test_chat_to_the_real_one_both_endings_are_named(ctest_t *test) {
    char old[SHEET_KIT_HEX + 1] = {0};
    sheet_open(test, 1, SHEET_JPG);
    sheet_kit_name(test, 1);
    sheet_kit_text(test, 1);
    sheet_kit_bot(test, 1);
    sheet_kit_read(test, sheet_before);
    CHECK(test, strstr(sheet_before, "\nchannel_name: Night room\n") != NULL);
    CHECK(test, strstr(sheet_before, " (chat ending in 7776, location with a short number), as a feed post, with the TEST bot") != NULL);
    memcpy(old, sheet_kit_hash(), SHEET_KIT_HEX);
    sheet_kit_chat(test, 1);
    sheet_refused_with(test, old, "new content_hash. It was shown for chat ending in 7776 with the TEST bot. Now it goes to chat ending in 7778"
                                  " with the TEST bot, channel \"Night room\".");
    sheet_live_bot(test);
    sheet_refused_with(test, old, " It was shown for chat ending in 7776 with the TEST bot. Now it goes to chat ending in 7778, channel \"Night room\".");
    approval_kit_restart(test);
    sheet_refused_with(test, old, " It was shown for chat ending in 7776 with the TEST bot. Now it goes to chat ending in 7778, channel \"Night room\".");
    approval_kit_set_place(test, "-1007770001111");
    sheet_refused_with(test, old, "new content_hash. Now it goes to chat ending in 1111, channel \"Night room\".");
    sheet_kit_read(test, sheet_after);
    CHECK(test, strstr(sheet_after, "(chat ending in 1111, ") != NULL && strstr(sheet_after, "0001111") == NULL);
}

static void t_a_setting_that_changes_neither_words_nor_place_costs_no_new_look(ctest_t *test) {
    for (uint8_t channel = 1; channel <= SHEET_CHANNELS; channel++) {
        sheet_open(test, channel, SHEET_JPG);
        sheet_kit_mode(test, channel);
        CHECK(test, !sheet_kit_give_back(test, sheet_kit_hash(), false));
        sheet_kit_set_channel(test, channel, (e2e_chan_spec){.mode = 1, .service = channel, .flags = EDITORIAL_CHAN_CAN_EDIT, .image_max = 4});
        CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), channel, 1u), EVSTEP_DONE);
        sheet_kit_chat(test, channel);
        approval_kit_address(test, APPROVAL_KIT_BASE);
        CHECK(test, sheet_kit_give_back(test, sheet_kit_hash(), false));
    }
}

static void t_a_sheet_from_before_this_version_is_refused_once(ctest_t *test) {
    static const char digits[] = "0123456789abcdef";
    char old[SHEET_KIT_HEX + 1] = {0};
    const posts_entry *post;
    sheet_open(test, 1, SHEET_JPG);
    post = approval_kit_post();
    for (size_t index = 0; index < sizeof post->content_hash; index++) {
        old[2u * index] = digits[post->content_hash[index] >> 4u];
        old[2u * index + 1u] = digits[post->content_hash[index] & 15u];
    }
    CHECK(test, !sheet_kit_give_back(test, old, false));
    CHECK(test, approval_kit_says(SHEET_WORDS));
    CHECK(test, sheet_kit_give_back(test, sheet_kit_hash(), false));
}

CTEST_SUITE("posting_sheet_system",
            {"a_sheet_that_reads_otherwise_now_approves_nothing", t_a_sheet_that_reads_otherwise_now_approves_nothing},
            {"nor_does_it_in_a_period", t_nor_does_it_in_a_period},
            {"the_sheet_shown_after_the_change_approves", t_the_sheet_shown_after_the_change_approves},
            {"a_new_text_of_a_live_post_holds_to_its_place_too", t_a_new_text_of_a_live_post_holds_to_its_place_too},
            {"a_sheet_that_said_change_never_sends_and_the_other_way_round", t_a_sheet_that_said_change_never_sends_and_the_other_way_round},
            {"from_the_test_chat_to_the_real_one_both_endings_are_named", t_from_the_test_chat_to_the_real_one_both_endings_are_named},
            {"a_setting_that_changes_neither_words_nor_place_costs_no_new_look",
             t_a_setting_that_changes_neither_words_nor_place_costs_no_new_look},
            {"a_sheet_from_before_this_version_is_refused_once", t_a_sheet_from_before_this_version_is_refused_once})
