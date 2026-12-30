#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/post_names/post_names.h"

enum { NAMES_CHANNEL = 3 };

static posting_content_state names_content;
static drafting_state names_drafting;
static posts_entry names_entry;

static void names_reset(void) {
    memset(&names_content, 0, sizeof names_content);
    memset(&names_drafting, 0, sizeof names_drafting);
    memset(&names_entry, 0, sizeof names_entry);
    memset(names_entry.event_id, 7, sizeof names_entry.event_id);
}

static void names_check(ctest_t *test, const char *wanted) {
    CHECK(test, core_str_eq(post_names_title(&names_content, &names_entry), core_str_from_cstr(wanted)));
}

static void t_without_an_event(ctest_t *test) {
    names_reset();
    names_check(test, "(event not known)");
    names_entry.origin = EDITORIAL_ORIGIN_PERSON;
    names_check(test, "(written by a person)");
    names_entry.state = EDITORIAL_POST_WITHDRAWN_STATE;
    names_check(test, "(written by a person)");
    names_entry.reason = EDITORIAL_WITHDRAW_EVENT_CANCELLED;
    names_check(test, "(event removed)");
    names_entry.reason = EDITORIAL_WITHDRAW_EVENT_REMOVED;
    names_check(test, "(event removed)");
}

static void t_the_name_of_the_event(ctest_t *test) {
    posting_content_event *event = &names_content.events[0];
    names_reset();
    event->used = 1;
    memcpy(event->event_id, names_entry.event_id, sizeof names_entry.event_id);
    names_check(test, "(no name)");
    event->has_name = 1;
    names_check(test, "(no name)");
    memcpy(event->name, "Winter Show", 11);
    event->name_len = 11;
    names_check(test, "Winter Show");
    event->name_len = CALENDAR_TEXT_MAX + 1;
    names_check(test, "(no name)");
}

static void t_the_name_is_written_behind_what_is_there(ctest_t *test) {
    char text[64] = "";
    posting_view_buf buf = {.data = text, .cap = sizeof text - 1u};
    names_reset();
    posting_view_buf_cstr(&buf, "post ");
    post_names_put_title(&buf, &names_content, &names_entry);
    CHECK_EQ_STR(test, text, "post (event not known)");
}

static void t_the_name_of_the_channel(ctest_t *test) {
    drafting_channel *channel = &names_drafting.channels[1];
    names_reset();
    CHECK_EQ_U64(test, post_names_channel(&names_drafting, NAMES_CHANNEL).len, 0);
    channel->used = 1;
    channel->channel = NAMES_CHANNEL;
    memcpy(channel->name, "chan", 4);
    channel->name_bytes = 4;
    CHECK(test, core_str_eq(post_names_channel(&names_drafting, NAMES_CHANNEL), core_str_from_cstr("chan")));
    CHECK_EQ_U64(test, post_names_channel(&names_drafting, NAMES_CHANNEL + 1).len, 0);
    channel->name_bytes = EDITORIAL_CHANNEL_NAME_MAX + 1;
    CHECK_EQ_U64(test, post_names_channel(&names_drafting, NAMES_CHANNEL).len, 0);
}

CTEST_SUITE("post_names", {"without_an_event", t_without_an_event}, {"the_name_of_the_event", t_the_name_of_the_event},
            {"the_name_is_written_behind_what_is_there", t_the_name_is_written_behind_what_is_there},
            {"the_name_of_the_channel", t_the_name_of_the_channel})
