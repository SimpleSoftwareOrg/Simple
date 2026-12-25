#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/drafting.h"

static drafting_state undrafted_state;
static posting_content_state undrafted_content;
static char undrafted_text[256];

static void undrafted_reset(void) {
    memset(&undrafted_state, 0, sizeof undrafted_state);
    memset(&undrafted_content, 0, sizeof undrafted_content);
    memset(undrafted_text, 0, sizeof undrafted_text);
}

static void undrafted_event(const uint8_t event_id[CALENDAR_ID_BYTES], int64_t start_utc) {
    drafting_event *event = &undrafted_state.events[0];
    memcpy(event->event_id, event_id, CALENDAR_ID_BYTES);
    event->used = 1u;
    event->has_core = 1u;
    event->core.brand = 1u;
    event->core.kind = 1u;
    event->core.status = DRAFTING_STATUS_PUBLISHED;
    event->core.start_utc = start_utc;
}

static void undrafted_route_and_channel(uint8_t channel, const char lang[EDITORIAL_LANG_BYTES]) {
    drafting_channel *chan = &undrafted_state.channels[channel - 1u];
    drafting_route *route = &undrafted_state.routes[0];
    chan->channel = channel;
    chan->enabled = 1u;
    chan->used = 1u;
    route->route_id = 1u;
    route->channel = channel;
    route->brand = 1u;
    route->kind_mask = 0xFFu;
    route->enabled = 1u;
    route->used = 1u;
    memcpy(route->lang, lang, EDITORIAL_LANG_BYTES);
}

static void undrafted_form(uint8_t channel, const char lang[EDITORIAL_LANG_BYTES]) {
    posting_route_form *form = &undrafted_content.places.forms[0];
    undrafted_content.places.routes[0] = undrafted_state.routes[0];
    form->route_id = 1u;
    form->channel = channel;
    form->parts = EDITORIAL_FORM_PART_DATE;
    form->enabled = 1u;
    form->text_max_chars = 500u;
    memcpy(form->lang_two, lang, EDITORIAL_LANG_BYTES);
}

static void t_drafting_undrafted_no_event(ctest_t *test) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {1u};
    posting_view_buf buf = {.data = undrafted_text, .cap = sizeof undrafted_text - 1u};
    undrafted_reset();
    drafting_put_undrafted(&buf, &undrafted_state, &undrafted_content, event_id);
    CHECK_EQ_U64(test, buf.used, 0u);
    CHECK_EQ_STR(test, undrafted_text, "");
    drafting_put_undrafted(NULL, &undrafted_state, &undrafted_content, event_id);
    drafting_put_undrafted(&buf, NULL, &undrafted_content, event_id);
    drafting_put_undrafted(&buf, &undrafted_state, NULL, event_id);
    drafting_put_undrafted(&buf, &undrafted_state, &undrafted_content, NULL);
    CHECK_EQ_U64(test, buf.used, 0u);
}

static void t_drafting_undrafted_no_route(ctest_t *test) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {2u};
    posting_view_buf buf = {.data = undrafted_text, .cap = sizeof undrafted_text - 1u};
    undrafted_reset();
    undrafted_event(event_id, 1700000000);
    drafting_put_undrafted(&buf, &undrafted_state, &undrafted_content, event_id);
    CHECK_EQ_U64(test, buf.used, 0u);
    CHECK_EQ_STR(test, undrafted_text, "");
}

static void t_drafting_undrafted_one_route_without_draft(ctest_t *test) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {3u};
    static const char lang[EDITORIAL_LANG_BYTES] = {'e', 'n'};
    posting_view_buf buf = {.data = undrafted_text, .cap = sizeof undrafted_text - 1u};
    undrafted_reset();
    undrafted_event(event_id, 1700000000);
    undrafted_route_and_channel(4u, lang);
    undrafted_form(4u, lang);
    drafting_put_undrafted(&buf, &undrafted_state, &undrafted_content, event_id);
    CHECK_EQ_STR(test, undrafted_text, "ch=4 lang=en post=none, no draft: the venue's time zone is not set\n");
}

static void t_drafting_count_soon_counts_fresh_event(ctest_t *test) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {4u};
    static const char lang[EDITORIAL_LANG_BYTES] = {'e', 'n'};
    undrafted_reset();
    CHECK_EQ_U64(test, drafting_count_soon(NULL, &undrafted_content, 1000), 0u);
    CHECK_EQ_U64(test, drafting_count_soon(&undrafted_state, NULL, 1000), 0u);
    CHECK_EQ_U64(test, drafting_count_soon(&undrafted_state, &undrafted_content, 1000), 0u);
    undrafted_event(event_id, 1000 + 86400);
    undrafted_route_and_channel(4u, lang);
    CHECK_EQ_U64(test, drafting_count_soon(&undrafted_state, &undrafted_content, 1000), 1u);
}

static void t_drafting_count_soon_counts_a_draft_behind(ctest_t *test) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {5u};
    static const char lang[EDITORIAL_LANG_BYTES] = {'e', 'n'};
    drafting_post *post = &undrafted_state.posts[0];
    undrafted_reset();
    undrafted_event(event_id, 1000 + 86400);
    undrafted_route_and_channel(4u, lang);
    CHECK(test, drafting_post_id(event_id, 4u, lang, post->post_id));
    memcpy(post->event_id, event_id, EDITORIAL_ID_BYTES);
    post->used = 1u;
    post->state = EDITORIAL_POST_DRAFT;
    post->revision = 1u;
    post->event_known = 1u;
    CHECK_EQ_U64(test, drafting_count_soon(&undrafted_state, &undrafted_content, 1000), 1u);
    post->touched = DRAFTING_TOUCH_EDITED;
    CHECK_EQ_U64(test, drafting_count_soon(&undrafted_state, &undrafted_content, 1000), 0u);
}

CTEST_SUITE("drafting_undrafted",
            {"no_event", t_drafting_undrafted_no_event},
            {"no_route", t_drafting_undrafted_no_route},
            {"one_route_without_draft", t_drafting_undrafted_one_route_without_draft},
            {"count_soon_counts_fresh_event", t_drafting_count_soon_counts_fresh_event},
            {"count_soon_counts_a_draft_behind", t_drafting_count_soon_counts_a_draft_behind})
