#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_press_ask_sheet_kit.h"
#include "ctest/ctest.h"

static char place_post[POSTS_KIT_DIGITS + 1];
static char place_keys[8];
static uint32_t place_count;

static bool place_route(const char *chat) {
    static char words[SHEET_KIT_ARGS_BYTES];
    int written = snprintf(words, sizeof words,
                           "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,\"destinations\":[{\"kind\":1,\"value\":\"%s\"}]",
                           chat);
    return written > 0 && (size_t)written < sizeof words && sheet_kit_call(words);
}

static bool place_new_post(char out_id[POSTS_KIT_DIGITS + 1]) {
    int written = snprintf(place_keys, sizeof place_keys, "p%u", (unsigned)place_count++);
    return written > 0 && (size_t)written < sizeof place_keys && sheet_kit_compose(place_keys, "Two words.", out_id);
}

static bool place_approved(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (!place_new_post(place_post) || !sheet_kit_approve(place_post)) return false;
    }
    return true;
}

static bool place_asked(void) {
    return place_new_post(place_post) && sheet_kit_ask(place_post);
}

static bool place_says(const char *line) {
    return strstr(sheet_kit_lines, line) != NULL;
}

static bool place_start(void) {
    place_count = 0;
    return sheet_kit_start_bare();
}

static void t_first_yes(ctest_t *test) {
    CHECK(test, place_start() && place_asked());
    CHECK(test, place_says("|Destination: the first yes on this channel that Simple remembers. Check where it goes.|"));
    CHECK(test, place_says("|Bot: the REAL bot|"));
}

static void t_one_and_all_the_same(ctest_t *test) {
    CHECK(test, place_start() && place_approved(1) && place_asked());
    CHECK(test, place_says("|Destination: the same as for the one earlier approved post on this channel.|"));
    CHECK(test, place_approved(2) && place_asked());
    CHECK(test, place_says("|Destination: the same as for all 3 earlier approved posts on this channel.|"));
}

static void t_real_place_after_the_test_place(ctest_t *test) {
    CHECK(test, place_start());
    CHECK(test, sheet_kit_call("\"action\":\"rule_set\",\"kind\":\"test_account\",\"channel\":1,\"enabled\":true"));
    CHECK(test, place_approved(3));
    CHECK(test, sheet_kit_call("\"action\":\"rule_set\",\"kind\":\"test_account\",\"channel\":1,\"enabled\":false"));
    CHECK(test, place_route("-1001118887776") && place_asked());
    CHECK(test, place_says("(chat ending in 7776), as a feed post (mark 0221)|Bot: the REAL bot|"));
    CHECK(test, place_says("|Destination: ANOTHER one than for all 3 earlier approved posts on this channel. Check where it goes.|"));
}

static bool place_one_other(void) {
    return place_start() && place_approved(1) && place_route("-1001118887776") && place_asked();
}

static bool place_two_more(void) {
    return place_approved(1) && place_route("-1009998887776") && place_approved(1) && place_asked();
}

static void t_one_other_and_some_the_same(ctest_t *test) {
    CHECK(test, place_one_other());
    CHECK(test, place_says("|Destination: ANOTHER one than for the one earlier approved post on this channel. Check where it goes.|"));
    CHECK(test, place_two_more());
    CHECK(test, place_says("|Destination: 2 of 3 earlier approved posts on this channel have the same one.|"));
}

static bool place_live(void) {
    char more[64];
    int written = snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000 + 600));
    return written > 0 && sheet_kit_on_post("schedule", place_post, more) && sheet_kit_run(SHEET_KIT_HOUR_MS);
}

static bool place_one_withdrawn(void) {
    return place_start() && place_approved(1) && sheet_kit_on_post("withdraw", place_post, "");
}

static void t_withdrawn_and_live_count_a_draft_does_not(ctest_t *test) {
    char draft[POSTS_KIT_DIGITS + 1];
    CHECK(test, place_one_withdrawn());
    CHECK(test, place_approved(1));
    CHECK(test, place_live());
    CHECK(test, place_new_post(draft) && place_asked());
    CHECK(test, place_says("|Destination: the same as for all 2 earlier approved posts on this channel.|"));
    CHECK(test, place_says("|After your yes: nothing goes out while this channel is stopped; when it runs again in time, it still has to be scheduled|"));
}

static void t_a_live_post_whose_channel_moved_opens_no_question(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_live_correction(place_post));
    CHECK(test, place_route("-1001118887776") && sheet_kit_show_post(place_post));
    CHECK(test, strstr(sheet_kit_show, "after approve: Simple changes nothing online") != NULL);
    CHECK_EQ_U64(test, page_ask_tap_post(place_post, sheet_kit_hash, "page01"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"An earlier text of this post is online, or may still be. Look at the post.\"}");
}

static void t_a_post_that_leaves_by_itself_says_so(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(place_post));
    CHECK(test, sheet_kit_call("\"action\":\"rule_set\",\"kind\":\"week_batch_add\",\"channel\":1"));
    CHECK(test, sheet_kit_ask(place_post));
    CHECK(test, place_says("|After your yes: it goes out by itself"));
    CHECK(test, place_says("|Bot: the REAL bot|"));
}

CTEST_SUITE("clubd_page_press_ask_sheet_place", {"first_yes", t_first_yes},
            {"one_and_all_the_same", t_one_and_all_the_same},
            {"real_place_after_the_test_place", t_real_place_after_the_test_place},
            {"one_other_and_some_the_same", t_one_other_and_some_the_same},
            {"withdrawn_and_live_count_a_draft_does_not", t_withdrawn_and_live_count_a_draft_does_not},
            {"a_live_post_whose_channel_moved_opens_no_question", t_a_live_post_whose_channel_moved_opens_no_question},
            {"a_post_that_leaves_by_itself_says_so", t_a_post_that_leaves_by_itself_says_so})
