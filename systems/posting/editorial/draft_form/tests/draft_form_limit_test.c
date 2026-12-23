#include <string.h>

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/draft_form/tests/draft_form_check.h"

enum {
    LIMIT_TITLE = 1,
    LIMIT_DATE = 2,
    LIMIT_SHORT = 4,
    LIMIT_FULL = 8,
    LIMIT_LINEUP = 16,
    LIMIT_DRESS = 32,
    LIMIT_PRICES = 64,
    LIMIT_ALL = 127,
    LIMIT_LINK = 128,
    LIMIT_TITLE_LETTERS = 56,
    LIMIT_GAP = 2,
    LIMIT_EMOJIS = 10
};

typedef struct limit_channel {
    uint8_t service;
    uint32_t caption;
    uint8_t emoji_units;
} limit_channel;

typedef struct limit_step {
    uint32_t limit;
    uint8_t dropped;
    const char *text;
} limit_step;

static const limit_channel limit_channels[] = {
    {CHANNELS_SERVICE_BOT, 1024u, 2u},
    {CHANNELS_SERVICE_BROADCAST, 768u, 1u},
    {CHANNELS_SERVICE_BUSINESS, 1500u, 1u},
    {CHANNELS_SERVICE_SOCIAL_FEED, 2000u, 1u},
    {CHANNELS_SERVICE_PHOTO_NET, 2200u, 1u},
    {CHANNELS_SERVICE_NONE, 900u, 2u}
};

static const char limit_title[] = "Fifty-six letters make the longest title of the calendar";
static char limit_text[CALENDAR_DESCRIPTION_BG_MAX + 1u];

static size_t limit_fill(uint32_t emojis, uint32_t letters) {
    size_t used = 0;
    for (uint32_t index = 0; index < emojis; index++) {
        memcpy(limit_text + used, "\xF0\x9F\x8E\x89", 4u);
        used += 4u;
    }
    for (uint32_t index = 0; index < letters; index++) {
        memcpy(limit_text + used, "ж", 2u);
        used += 2u;
    }
    limit_text[used] = '\0';
    return used;
}

static void limit_open(const limit_channel *channel, uint32_t letters) {
    draft_form_kit_open(LIMIT_TITLE | LIMIT_FULL);
    draft_form_kit_two_languages("bg", "\0\0");
    draft_form_kit_channel(channel->service, 4096u, channel->caption);
    draft_form_kit_image_add("portrait", 1u);
    draft_form_kit_now.event.name = draft_form_kit_slice(limit_title, CALENDAR_TEXT_MAX);
    draft_form_kit_now.event.description_bg = (draft_text_slice){limit_text, limit_fill(LIMIT_EMOJIS, letters), 8192u};
}

static void test_each_channel_takes_its_limit_and_not_one_more(ctest_t *test) {
    CHECK_EQ_U64(test, strlen(limit_title), LIMIT_TITLE_LETTERS);
    for (size_t index = 0; index < sizeof limit_channels / sizeof limit_channels[0]; index++) {
        const limit_channel *channel = &limit_channels[index];
        uint32_t letters = channel->caption - LIMIT_TITLE_LETTERS - LIMIT_GAP - LIMIT_EMOJIS * channel->emoji_units;
        limit_open(channel, letters);
        CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
        CHECK_EQ_U64(test, draft_form_kit_now.draft.units, channel->caption);
        CHECK_EQ_U64(test, draft_form_kit_now.draft.limit, channel->caption);
        CHECK_EQ_U64(test, draft_form_kit_now.draft.dropped_parts, 0u);
        limit_open(channel, letters + 1u);
        draft_form_kit_text_is(test, limit_title);
        CHECK_EQ_U64(test, draft_form_kit_now.draft.dropped_parts, LIMIT_FULL);
    }
}

static void test_a_text_without_a_picture_has_the_text_limit(ctest_t *test) {
    draft_form_kit_open(LIMIT_TITLE);
    draft_form_kit_channel(CHANNELS_SERVICE_BOT, 4096u, 1024u);
    draft_form_kit_text_is(test, "Lantern Night");
    CHECK_EQ_U64(test, draft_form_kit_now.draft.limit, 4096u);
    draft_form_kit_image_add("portrait", 1u);
    draft_form_kit_text_is(test, "Lantern Night");
    CHECK_EQ_U64(test, draft_form_kit_now.draft.limit, 1024u);
}

static void test_the_smaller_limit_of_form_and_channel_counts(ctest_t *test) {
    draft_form_kit_open(LIMIT_TITLE);
    draft_form_kit_channel(CHANNELS_SERVICE_BOT, 4096u, 1024u);
    draft_form_kit_now.form.text_max_chars = 300u;
    draft_form_kit_text_is(test, "Lantern Night");
    CHECK_EQ_U64(test, draft_form_kit_now.draft.limit, 300u);
    draft_form_kit_now.form.text_max_chars = 8000u;
    draft_form_kit_text_is(test, "Lantern Night");
    CHECK_EQ_U64(test, draft_form_kit_now.draft.limit, 4096u);
    draft_form_kit_now.channel.flags = EDITORIAL_CHAN_TEXT_UNLIMITED;
    draft_form_kit_text_is(test, "Lantern Night");
    CHECK_EQ_U64(test, draft_form_kit_now.draft.limit, 8000u);
}

static void test_parts_go_whole_and_in_order(ctest_t *test) {
    static const limit_step steps[] = {
        {186u, 0u, "8.11 | 18:00\nLantern Night\n\nA quiet evening.\n\nPaper lamps in every room.\n\n"
                   "Lineup: DJ Nova, DJ Kestrel\n\nDress code: Warm colours.\n\nTickets: 5.00 EUR / person\n\nDetails: https://a.example/x"},
        {185u, 64u, "8.11 | 18:00\nLantern Night\n\nA quiet evening.\n\nPaper lamps in every room.\n\n"
                    "Lineup: DJ Nova, DJ Kestrel\n\nDress code: Warm colours.\n\nDetails: https://a.example/x"},
        {157u, 72u, "8.11 | 18:00\nLantern Night\n\nA quiet evening.\n\n"
                    "Lineup: DJ Nova, DJ Kestrel\n\nDress code: Warm colours.\n\nDetails: https://a.example/x"},
        {129u, 104u, "8.11 | 18:00\nLantern Night\n\nA quiet evening.\n\nLineup: DJ Nova, DJ Kestrel\n\nDetails: https://a.example/x"},
        {102u, 120u, "8.11 | 18:00\nLantern Night\n\nA quiet evening.\n\nDetails: https://a.example/x"},
        {73u, 248u, "8.11 | 18:00\nLantern Night\n\nA quiet evening."},
        {43u, 252u, "8.11 | 18:00\nLantern Night"},
        {26u, 252u, "8.11 | 18:00\nLantern Night"}
    };
    for (size_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        draft_form_kit_open(LIMIT_ALL);
        draft_form_kit_now.event.ticket_count = 1u;
        draft_form_kit_now.tickets[0].en_len = 0;
        draft_form_kit_now.tickets[0].price = 500;
        draft_form_kit_now.request.link = core_str_from_cstr("https://a.example/x");
        draft_form_kit_now.form.text_max_chars = (uint16_t)steps[index].limit;
        draft_form_kit_text_is(test, steps[index].text);
        CHECK_EQ_U64(test, draft_form_kit_now.draft.dropped_parts, steps[index].dropped);
    }
}

static void test_a_title_and_date_that_do_not_fit_make_no_draft(ctest_t *test) {
    draft_form_kit_open(LIMIT_ALL);
    draft_form_kit_image_add("portrait", 1u);
    draft_form_kit_now.form.text_max_chars = 25u;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_TOO_LONG);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.text_bytes, 0u);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.image_count, 0u);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.units, 26u);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.limit, 25u);
}

static void test_a_text_that_loses_everything_makes_no_draft(ctest_t *test) {
    draft_form_kit_open(LIMIT_SHORT);
    draft_form_kit_now.form.text_max_chars = 15u;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_TOO_LONG);
    draft_form_kit_now.form.text_max_chars = 16u;
    draft_form_kit_text_is(test, "A quiet evening.");
}

static void test_a_part_goes_from_both_languages(ctest_t *test) {
    draft_form_kit_open(LIMIT_DATE | LIMIT_SHORT | LIMIT_DRESS);
    draft_form_kit_two_languages("bg", "en");
    draft_form_kit_now.form.text_max_chars = 80u;
    draft_form_kit_text_is(test, "8.11 | 18:00\n\nТиха вечер.\n\n---\n\n8.11 | 18:00\n\nA quiet evening.");
    CHECK_EQ_U64(test, draft_form_kit_now.draft.dropped_parts, LIMIT_DRESS);
}

static void test_no_text_is_longer_than_a_draft_can_hold(ctest_t *test) {
    draft_form_kit_open(LIMIT_TITLE | LIMIT_FULL);
    draft_form_kit_two_languages("bg", "\0\0");
    draft_form_kit_now.event.description_bg = (draft_text_slice){limit_text, limit_fill(1u, 4086u), 8192u};
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.text_bytes, 8191u);
    draft_form_kit_now.event.description_bg = (draft_text_slice){limit_text, limit_fill(1u, 4087u), 8192u};
    draft_form_kit_text_is(test, "Lantern Night");
}

static void test_the_smallest_limit_holds_the_longest_name_and_date(ctest_t *test) {
    static const char *const second[] = {"\0\0", "en"};
    for (uint32_t index = 0; index < 2u * CHANNELS_SERVICE_PHOTO_NET; index++) {
        draft_form_kit_open(LIMIT_TITLE | LIMIT_DATE);
        draft_form_kit_two_languages("bg", second[index % 2u]);
        draft_form_kit_channel(drafting_u8_of(index / 2u + 1u), 4096u, 1024u);
        draft_form_kit_now.event.name = draft_form_kit_slice(limit_title, CALENDAR_TEXT_MAX);
        draft_form_kit_now.form.date_style = 1u;
        draft_form_kit_now.form.text_max_chars = draft_form_text_min(&draft_form_kit_now.form);
        CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
        CHECK_EQ_U64(test, draft_form_kit_now.draft.units, index % 2u == 0 ? 80u : 167u);
        draft_form_kit_now.form.text_max_chars -= 1u;
        CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_TOO_LONG);
    }
    CHECK_EQ_U64(test, draft_form_text_min(NULL), 80u);
}

static void test_no_date_line_is_longer_than_the_limit_counts_on(ctest_t *test) {
    draft_form_kit_open(LIMIT_DATE);
    draft_form_kit_now.form.date_style = 1u;
    for (uint32_t day = 0; day < 800u; day++) {
        draft_form_kit_two_languages(day % 2u == 0 ? "bg" : "en", "\0\0");
        CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
        CHECK(test, draft_form_kit_now.draft.units <= DRAFT_FORM_DATE_MAX);
        draft_form_kit_now.event.start_utc += 86400;
    }
}

static void test_a_part_that_was_left_out_is_not_used(ctest_t *test) {
    draft_form_kit_open(LIMIT_TITLE | LIMIT_FULL);
    CHECK_EQ_U64(test, draft_form_used_fields(&draft_form_kit_now.request, 0), 2u);
    draft_form_kit_now.form.text_max_chars = 20u;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.dropped_parts, LIMIT_FULL);
    CHECK_EQ_U64(test, draft_form_kit_now.draft.used_fields, 0u);
    CHECK_EQ_U64(test, draft_form_used_fields(&draft_form_kit_now.request, 0), 0u);
    draft_form_kit_now.form.text_max_chars = 5u;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_TOO_LONG);
    CHECK_EQ_U64(test, draft_form_used_fields(&draft_form_kit_now.request, 1u), 258u);
}

static uint8_t limit_pictures(uint8_t service, uint8_t channel_max, uint8_t story) {
    draft_form_kit_open(LIMIT_TITLE);
    draft_form_kit_channel(service, 4096u, 1024u);
    draft_form_kit_now.channel.image_max = channel_max;
    draft_form_kit_now.request.is_story = story;
    draft_form_kit_now.form.image_max = 4u;
    draft_form_kit_image_add("one", 1u);
    draft_form_kit_image_add("two", 2u);
    draft_form_kit_image_add("three", 3u);
    draft_form_kit_image_add("four", 4u);
    return draft_form_kit_build() == DRAFT_FORM_READY ? draft_form_kit_now.draft.image_count : UINT8_MAX;
}

static void test_no_more_pictures_than_the_channel_sends(ctest_t *test) {
    CHECK_EQ_U64(test, limit_pictures(CHANNELS_SERVICE_BOT, 4u, 0), 1u);
    CHECK_EQ_U64(test, limit_pictures(CHANNELS_SERVICE_BROADCAST, 4u, 0), 1u);
    CHECK_EQ_U64(test, limit_pictures(CHANNELS_SERVICE_BUSINESS, 4u, 0), 1u);
    CHECK_EQ_U64(test, limit_pictures(CHANNELS_SERVICE_SOCIAL_FEED, 4u, 0), 1u);
    CHECK_EQ_U64(test, limit_pictures(CHANNELS_SERVICE_PHOTO_NET, 10u, 0), 4u);
    CHECK_EQ_U64(test, limit_pictures(CHANNELS_SERVICE_PHOTO_NET, 3u, 0), 3u);
    CHECK_EQ_U64(test, limit_pictures(CHANNELS_SERVICE_PHOTO_NET, 10u, 1u), 1u);
}

CTEST_SUITE("draft_form_limit",
            {"each_channel_takes_its_limit_and_not_one_more", test_each_channel_takes_its_limit_and_not_one_more},
            {"a_text_without_a_picture_has_the_text_limit", test_a_text_without_a_picture_has_the_text_limit},
            {"the_smaller_limit_of_form_and_channel_counts", test_the_smaller_limit_of_form_and_channel_counts},
            {"parts_go_whole_and_in_order", test_parts_go_whole_and_in_order},
            {"a_title_and_date_that_do_not_fit_make_no_draft", test_a_title_and_date_that_do_not_fit_make_no_draft},
            {"a_text_that_loses_everything_makes_no_draft", test_a_text_that_loses_everything_makes_no_draft},
            {"a_part_goes_from_both_languages", test_a_part_goes_from_both_languages},
            {"no_text_is_longer_than_a_draft_can_hold", test_no_text_is_longer_than_a_draft_can_hold},
            {"the_smallest_limit_holds_the_longest_name_and_date", test_the_smallest_limit_holds_the_longest_name_and_date},
            {"no_date_line_is_longer_than_the_limit_counts_on", test_no_date_line_is_longer_than_the_limit_counts_on},
            {"a_part_that_was_left_out_is_not_used", test_a_part_that_was_left_out_is_not_used},
            {"no_more_pictures_than_the_channel_sends", test_no_more_pictures_than_the_channel_sends})
