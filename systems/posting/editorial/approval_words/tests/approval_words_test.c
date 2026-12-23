#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_words/approval_words.h"

static char words_room[APPROVAL_WORDS_MAX];
static posting_content_state words_content;
static posting_content_approval words_found;
static char words_before[APPROVAL_WORDS_NOT_HELD + 1][APPROVAL_WORDS_MAX];

static posting_content_button words_button(const char *address) {
    posting_content_button button = {.status = POSTING_CONTENT_BUTTON_ADDRESS};
    size_t len = strlen(address);
    memcpy(&button.len, &len, 1);
    memcpy(button.address, address, len);
    return button;
}

static core_str_t words_of_case(uint8_t why, const posting_content_approval *found) {
    posting_view_buf buf = {.data = words_room, .cap = sizeof words_room};
    approval_words_case item = {.lead = "Not planned: ", .content = &words_content, .found = found, .why = why};
    approval_words_say(&buf, &item);
    return (core_str_t){words_room, buf.used};
}

static bool words_are(uint8_t why, const posting_content_approval *found, const char *expected) {
    return core_str_eq(words_of_case(why, found), core_str_from_cstr(expected));
}

static void t_a_moved_event_names_both_times(ctest_t *test) {
    posting_content_approval found = {.written_start_utc = 1800007200, .event_start_utc = 1800093600};
    memset(&words_content, 0, sizeof words_content);
    CHECK(test, words_are(7, &found, "Not planned: the event was moved from start_utc 1800007200 to start_utc 1800093600"
                                     " after this post was written. To post it after all, call edit, then approve, then"
                                     " schedule."));
    words_content.has_zone = 1;
    words_content.zone.std_offset_s = 7200;
    words_content.zone.dst_offset_s = 7200;
    CHECK(test, words_are(7, &found, "Not planned: the event was moved from Friday, 15 January 2027 at 12:00 to Saturday,"
                                     " 16 January 2027 at 12:00 after this post was written. To post it after all, call"
                                     " edit, then approve, then schedule."));
}

static void t_a_changed_address_names_both_addresses(ctest_t *test) {
    memset(&words_found, 0, sizeof words_found);
    words_found.approved = words_button("https://www.example.test/a/");
    words_found.current = words_button("https://www.example.test/b/");
    CHECK(test, words_are(8, &words_found, "Not planned: the button's address changed from https://www.example.test/a/ to"
                                     " https://www.example.test/b/ after this post was approved. To post it after all, call"
                                     " edit, then approve, then schedule."));
    words_found.current = (posting_content_button){0};
    CHECK(test, words_are(8, &words_found, "Not planned: the button's address changed from https://www.example.test/a/ to none"
                                     " after this post was approved. To post it after all, call edit, then approve, then"
                                     " schedule."));
}

static void t_cancelled_and_removed_read_differently(ctest_t *test) {
    CHECK(test, words_are(4, NULL, "Not planned: the event was cancelled. Nothing goes out for it. If a post is still live,"
                                   " call withdraw to take it down."));
    CHECK(test, words_are(3, NULL, "Not planned: the event is no longer in the calendar. Nothing goes out for it. If a post is"
                                   " still live, call withdraw to take it down."));
}

static void t_every_cause_has_its_own_words(ctest_t *test) {
    posting_content_approval found = {.written_start_utc = 1, .event_start_utc = 2};
    memset(&words_content, 0, sizeof words_content);
    CHECK_EQ_U64(test, words_of_case(0, &found).len, 0);
    CHECK_EQ_U64(test, words_of_case(20, &found).len, 0);
    for (uint8_t why = 1; why <= APPROVAL_WORDS_NOT_HELD; why++) {
        core_str_t words = words_of_case(why, &found);
        CHECK(test, words.len > 40 && words.len < APPROVAL_WORDS_MAX);
        memcpy(words_before[why], words.ptr, words.len);
        for (uint8_t other = 1; other < why; other++) CHECK(test, strcmp(words_before[why], words_before[other]) != 0);
    }
}

static void t_the_shown_cause_follows_the_state_of_the_post(ctest_t *test) {
    posting_content_approval found = {.send_why = 7, .edit_why = 10, .event_why = 4, .lost_why = 8};
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_DRAFT), 4);
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_STALE_STATE), 8);
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_WITHDRAWN_STATE), 8);
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_APPROVED_STATE), 7);
    found.for_edit = 1;
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_SCHEDULED_STATE), 7);
    found.edit_why = 0;
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_SCHEDULED_STATE), 0);
}

static void t_pictures_that_cannot_go_out_are_named(ctest_t *test) {
    posting_content_approval found = {.picture_count = 3, .picture_max = 1};
    CHECK(test, words_are(12, &found, "Not planned: a picture has no address under the picture base, so the post would go out"
                                      " without it. Change the pictures with edit, then approve, then schedule."));
    CHECK(test, words_are(13, &found, "Not planned: the post has 3 pictures, but its channel sends at most 1 in one post."
                                      " Change the pictures with edit, then approve, then schedule."));
}

static void t_pictures_come_after_every_other_cause(ctest_t *test) {
    posting_content_approval found = {.send_why = 7, .event_why = 4, .pictures_why = 13};
    CHECK_EQ_U64(test, approval_words_send_why(&found), 7);
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_DRAFT), 4);
    found.send_why = 0;
    found.event_why = 0;
    CHECK_EQ_U64(test, approval_words_send_why(&found), 13);
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_DRAFT), 13);
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_APPROVED_STATE), 13);
    found.pictures_why = 0;
    CHECK_EQ_U64(test, approval_words_send_why(&found), 0);
}

static void t_the_button_line_says_why_there_is_none(ctest_t *test) {
    static const char *const expected[5] = {"none", "https://www.example.test/a/", "none (the channel's base address is wrong)",
                                            "none (the event has no page name)", "none (the event's page name is wrong)"};
    for (uint8_t status = 0; status < 5; status++) {
        posting_view_buf buf = {.data = words_room, .cap = sizeof words_room};
        posting_content_button button = words_button("https://www.example.test/a/");
        button.status = status;
        approval_words_button(&buf, &button);
        CHECK(test, core_str_eq((core_str_t){words_room, buf.used}, core_str_from_cstr(expected[status])));
    }
}

CTEST_SUITE("approval_words",
            {"a_moved_event_names_both_times", t_a_moved_event_names_both_times},
            {"a_changed_address_names_both_addresses", t_a_changed_address_names_both_addresses},
            {"cancelled_and_removed_read_differently", t_cancelled_and_removed_read_differently},
            {"every_cause_has_its_own_words", t_every_cause_has_its_own_words},
            {"the_shown_cause_follows_the_state_of_the_post", t_the_shown_cause_follows_the_state_of_the_post},
            {"pictures_that_cannot_go_out_are_named", t_pictures_that_cannot_go_out_are_named},
            {"pictures_come_after_every_other_cause", t_pictures_come_after_every_other_cause},
            {"the_button_line_says_why_there_is_none", t_the_button_line_says_why_there_is_none})
