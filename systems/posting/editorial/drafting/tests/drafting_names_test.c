#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/drafting.h"

static drafting_state names_state;

static void names_channel(uint32_t slot, const drafting_channel *channel, const char *name) {
    names_state.channels[slot] = *channel;
    memcpy(names_state.channels[slot].name, name, strlen(name));
}

static bool names_same(core_str_t left, const char *right) {
    return left.len == strlen(right) && (left.len == 0 || memcmp(left.ptr, right, left.len) == 0);
}

static void t_names_a_channel_by_its_number(ctest_t *test) {
    memset(&names_state, 0, sizeof names_state);
    names_channel(0u, &(drafting_channel){.channel = 2u, .name_bytes = 3u}, "old");
    names_channel(1u, &(drafting_channel){.channel = 1u, .name_bytes = 3u, .used = 1u}, "one");
    names_channel(2u, &(drafting_channel){.channel = 2u, .name_bytes = 3u, .used = 1u}, "two");
    names_channel(3u, &(drafting_channel){.channel = 3u, .name_bytes = EDITORIAL_CHANNEL_NAME_MAX + 1u, .used = 1u}, "long");
    CHECK(test, names_same(drafting_channel_name(&names_state, 1u), "one"));
    CHECK(test, names_same(drafting_channel_name(&names_state, 2u), "two"));
    CHECK(test, drafting_channel_name(&names_state, 3u).ptr == NULL);
    CHECK(test, drafting_channel_name(&names_state, 4u).ptr == NULL);
}

static void t_names_an_event_by_its_title(ctest_t *test) {
    static const uint8_t EVENT[CALENDAR_ID_BYTES] = {7u};
    static const uint8_t OTHER[CALENDAR_ID_BYTES] = {8u};
    drafting_event *event = &names_state.events[1];
    memset(&names_state, 0, sizeof names_state);
    memcpy(event->event_id, EVENT, sizeof EVENT);
    memcpy(event->name, "Blue Party", 10u);
    event->name_len = 10u;
    event->used = 1u;
    CHECK(test, names_same(drafting_event_title(&names_state, EVENT), "Blue Party"));
    CHECK(test, drafting_event_title(&names_state, OTHER).ptr == NULL);
    event->name_len = CALENDAR_TEXT_MAX + 1u;
    CHECK(test, drafting_event_title(&names_state, EVENT).ptr == NULL);
}

static void t_names_the_cuts_an_event_knows(ctest_t *test) {
    static drafting_event event;
    uint16_t both = CALENDAR_CUT_DESCRIPTION_EN | CALENDAR_CUT_DESCRIPTION_BG;
    memset(&event, 0, sizeof event);
    event.has_content = 1u;
    event.cut_fields = both;
    CHECK_EQ_U64(test, drafting_known_cut_mask(NULL, "en"), 0);
    CHECK_EQ_U64(test, drafting_known_cut_mask(&event, "en"), CALENDAR_CUT_DESCRIPTION_EN);
    CHECK_EQ_U64(test, drafting_known_cut_mask(&event, "bg"), CALENDAR_CUT_DESCRIPTION_BG);
    event.djs_bytes = 5u;
    CHECK_EQ_U64(test, drafting_known_cut_mask(&event, "en"), both);
}

static void t_names_used_fields_only_with_lengths(ctest_t *test) {
    static drafting_event event;
    static posting_content_state content;
    draft_form_aim aim = {.content = &content, .channel = 1u, .lang = {'e', 'n'}};
    uint8_t has_used = 9u;
    memset(&event, 0, sizeof event);
    CHECK_EQ_U64(test, drafting_known_used_fields(NULL, aim, 1u, &has_used), 0);
    CHECK_EQ_U64(test, has_used, 0);
    event.has_content = 1u;
    event.djs_bytes = 5u;
    CHECK_EQ_U64(test, drafting_known_used_fields(&event, aim, 1u, &has_used), 257u);
    CHECK_EQ_U64(test, has_used, 1);
    CHECK_EQ_U64(test, drafting_known_used_fields(&event, aim, 0u, &has_used), 1u);
}

CTEST_SUITE("drafting_names", {"a_channel_by_its_number", t_names_a_channel_by_its_number},
            {"an_event_by_its_title", t_names_an_event_by_its_title},
            {"the_cuts_an_event_knows", t_names_the_cuts_an_event_knows},
            {"used_fields_only_with_lengths", t_names_used_fields_only_with_lengths})
