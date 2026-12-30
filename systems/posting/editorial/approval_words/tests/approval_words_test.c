#include <string.h>

#include "ctest/ctest.h"
#include "rt/require.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"
#include "systems/posting/shared/posting_picture_form/posting_picture_form.h"

static char words_room[2 * APPROVAL_WORDS_MAX];
static posting_content_state words_content;
static posting_content_approval words_found;
static char words_before[APPROVAL_WORDS_WHYS][APPROVAL_WORDS_MAX];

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

static core_str_t words_moved(uint8_t is_moved) {
    const pub_follow_next next = {.is_moved = is_moved};
    posting_view_buf buf = {.data = words_room, .cap = sizeof words_room};
    approval_words_moved(&buf, &next);
    return (core_str_t){words_room, buf.used};
}

static void t_a_lost_place_is_not_called_a_change(ctest_t *test) {
    CHECK(test, core_str_eq(words_moved(1), core_str_from_cstr("this channel has another destination since then, so Simple cannot change the old post")));
    CHECK(test, core_str_eq(words_moved(2), core_str_from_cstr("Simple no longer knows where this message was sent, so Simple cannot change the old post")));
}

static void t_a_moved_event_names_both_times(ctest_t *test) {
    static const posting_content_approval found = {.written_start_utc = 1800007200, .event_start_utc = 1800093600};
    memset(&words_content, 0, sizeof words_content);
    CHECK(test, words_are(7, &found, "Not planned: the event was moved from Friday, 15 January 2027 at 10:00 UTC"
                                     " to Saturday, 16 January 2027 at 10:00 UTC"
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

static void t_a_new_text_beside_the_old_post_is_not_planned(ctest_t *test) {
    static posting_content_approval found;
    found = (posting_content_approval){.older_live = 1, .phase = POSTING_PHASE_AHEAD};
    CHECK(test, words_are(POSTING_APPROVAL_OLD_ONLINE, &found,
                          "Not planned: this channel cannot change the post that is online, so the new text is not sent. Take the old post down first:"
                          " call withdraw; if an alert then says that it is still online, do what the alert says. Then call edit, approve and schedule."));
    found.phase = POSTING_PHASE_BEGUN;
    CHECK(test, words_are(POSTING_APPROVAL_OLD_ONLINE, &found,
                          "Not planned: this channel cannot change the post that is online, so the new text is not sent. The post that is online stays as"
                          " it is; withdraw would take it back."));
}

static void t_an_older_message_that_came_is_changed_by_a_new_approval(ctest_t *test) {
    CHECK(test, words_are(POSTING_APPROVAL_OLD_CAME, NULL,
                          "Not planned: this text was approved as a new post, and then an older message of this post turned out to be online."
                          " Look at it with show, then approve it again for that message."));
}

static void t_every_cause_has_its_own_words(ctest_t *test) {
    static const posting_content_approval found = {.written_start_utc = 1, .event_start_utc = 2};
    memset(&words_content, 0, sizeof words_content);
    CHECK_EQ_U64(test, words_of_case(0, &found).len, 0);
    CHECK_EQ_U64(test, words_of_case(APPROVAL_WORDS_WHYS, &found).len, 0);
    for (uint8_t why = 1; why < APPROVAL_WORDS_WHYS; why++) {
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
    found = (posting_content_approval){.lost_why = POSTING_APPROVAL_OLD_CAME, .approve_again = 1};
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_STALE_STATE), POSTING_APPROVAL_OLD_CAME);
    found = (posting_content_approval){.send_why = 7, .edit_why = 10};
    found.for_edit = 1;
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_SCHEDULED_STATE), 7);
    found.edit_why = 0;
    CHECK_EQ_U64(test, approval_words_why(&found, EDITORIAL_POST_SCHEDULED_STATE), 0);
}

static void t_pictures_that_cannot_go_out_are_named(ctest_t *test) {
    static const posting_content_approval found = {.picture_count = 3, .picture_max = 1};
    CHECK(test, words_are(12, &found, "Not planned: a picture has no address under the picture base, so the post would go out"
                                      " without it. Change the pictures with edit, then approve, then schedule."));
    CHECK(test, words_are(13, &found, "Not planned: the post has 3 pictures, but its channel sends at most 1 in one post."
                                      " Change the pictures with edit, then approve, then schedule."));
}

static core_str_t words_of_form(uint8_t form, uint8_t composed) {
    posting_view_buf buf = {.data = words_room, .cap = sizeof words_room};
    approval_words_case item = {.lead = "Not approved: ", .content = &words_content, .found = &words_found,
                                .why = APPROVAL_WORDS_PICTURE_FORM, .form = form, .composed = composed};
    approval_words_say(&buf, &item);
    return (core_str_t){words_room, buf.used};
}

static void t_a_picture_of_the_wrong_form_names_the_way(ctest_t *test) {
    CHECK(test, core_str_eq(words_of_form(1, 0), core_str_from_cstr(
        "Not approved: this channel takes only pictures whose address ends in .jpg or .jpeg, and a picture of this post ends otherwise."
        " Give the event a .jpg or .jpeg picture in the calendar, or name another picture with edit. Or an owner sets a picture form"
        " that ends in .jpeg: posting_rule_set with kind image_form and a prefix such as jpeg/*.jpeg. Then approve, then schedule.")));
    CHECK(test, core_str_eq(words_of_form(1, 1), core_str_from_cstr(
        "Not approved: this channel takes only pictures whose address ends in .jpg or .jpeg, and a picture of this post ends otherwise."
        " Give another picture with compose, using only post_id and image_url, then do what its answer says.")));
    CHECK(test, core_str_eq(words_of_form(2, 1), core_str_from_cstr(
        "Not approved: this channel takes only JPEG pictures, and its setting media_formats leaves JPEG out."
        " An owner sets media_formats of this channel to 1 with posting_channel_desc_set. Then approve, then schedule.")));
}

static void t_a_format_nobody_documents_names_the_picture_form(ctest_t *test) {
    CHECK(test, core_str_eq(words_of_form(3u * 16u + POSTING_PICTURE_FORM_WEBP, 0), core_str_from_cstr(
        "Not approved: Google does not take WebP pictures, and a picture of this post is one."
        " An owner sets the channel's picture form: posting_rule_set with kind image_form. Or name another picture with edit."
        " Then approve, then schedule.")));
    CHECK(test, core_str_eq(words_of_form(5u * 16u + POSTING_PICTURE_FORM_PNG, 1), core_str_from_cstr(
        "Not approved: Instagram does not take PNG pictures, and a picture of this post is one."
        " Give another picture with compose, using only post_id and image_url, then do what its answer says.")));
}

static void words_fill_post(uint8_t service, uint16_t formats, const char *address) {
    static const char base[] = "https://media.example.test/";
    posting_content_post *post = &words_content.posts[3];
    posting_content_event *event = &words_content.events[2];
    size_t len = strlen(address);
    memset(&words_content, 0, sizeof words_content);
    post->used = 1;
    post->post_id[0] = 9;
    post->event_id[0] = 7;
    post->channel = 4;
    post->image_count = 1;
    memcpy(post->images, "poster", 6);
    event->used = 1;
    event->event_id[0] = 7;
    event->has_images = 1;
    event->images_count = 1;
    event->images[0].var_len = 6;
    memcpy(event->images[0].variant, "poster", 6);
    memcpy(&event->images[0].url_len, &len, sizeof event->images[0].url_len);
    memcpy(event->images[0].url, address, len);
    words_content.channels[3].has_desc = 1;
    words_content.channels[3].desc.service = service;
    words_content.channels[3].desc.media_formats = formats;
    words_content.has_image_base = 1;
    words_content.image_base_bytes = sizeof base - 1u;
    memcpy(words_content.image_base, base, sizeof base - 1u);
}

static void t_the_form_is_asked_for_the_address_that_goes_out(ctest_t *test) {
    const uint8_t *post_id = words_content.posts[3].post_id;
    words_fill_post(2, 1, "https://media.example.test/a.webp");
    CHECK_EQ_U64(test, approval_words_picture_form(&words_content, post_id), 1);
    CHECK(test, approval_words_picture_form(&words_content, post_id) != 0);
    CHECK(test, posting_route_take_prefix(&words_content.places, 4, core_str_from_cstr("as=jpeg/")));
    CHECK_EQ_U64(test, approval_words_picture_form(&words_content, post_id), 1);
    words_fill_post(2, 1, "https://media.example.test/a.jpg");
    CHECK(test, approval_words_picture_form(&words_content, post_id) == 0);
    words_content.channels[3].desc.media_formats = 2;
    CHECK_EQ_U64(test, approval_words_picture_form(&words_content, post_id), 2);
    words_content.channels[3].has_desc = 0;
    CHECK_EQ_U64(test, approval_words_picture_form(&words_content, post_id), 0);
    words_fill_post(1, 1, "https://media.example.test/a.webp");
    CHECK_EQ_U64(test, approval_words_picture_form(&words_content, post_id), 16u + POSTING_PICTURE_FORM_WEBP);
    CHECK(test, posting_route_take_prefix(&words_content.places, 4, core_str_from_cstr("as=jpeg/")));
    CHECK_EQ_U64(test, approval_words_picture_form(&words_content, post_id), 0);
    words_fill_post(1, 1, "https://media.example.test/a");
    CHECK_EQ_U64(test, approval_words_picture_form(&words_content, post_id), 0);
    words_fill_post(2, 1, "https://other.example.test/a.webp");
    CHECK_EQ_U64(test, approval_words_picture_form(&words_content, post_id), 0);
    CHECK_EQ_U64(test, approval_words_picture_form(&words_content, words_content.posts[4].post_id), 0);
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

static void t_the_end_of_an_event_outweighs_its_start(ctest_t *test) {
    memset(&words_found, 0, sizeof words_found);
    words_found.phase = POSTING_PHASE_OVER;
    CHECK_EQ_U64(test, approval_words_too_late(&words_found), POSTING_APPROVAL_EVENT_OVER);
    words_found.event_why = POSTING_APPROVAL_EVENT_GONE;
    CHECK_EQ_U64(test, approval_words_too_late(&words_found), POSTING_APPROVAL_EVENT_GONE);
    words_found.phase = POSTING_PHASE_BEGUN;
    words_found.event_why = POSTING_APPROVAL_EVENT_CANCELLED;
    CHECK_EQ_U64(test, approval_words_too_late(&words_found), POSTING_APPROVAL_EVENT_CANCELLED);
    words_found.edits_live = 1;
    CHECK_EQ_U64(test, approval_words_too_late(&words_found), POSTING_APPROVAL_OK);
}

static bool words_hidden_by_hand(const char *typed, uint8_t is_moved) {
    const approval_words_post post = {.content = &words_content, .channel = 1, .next = {.typed = core_str_from_cstr(typed), .is_moved = is_moved}};
    posting_view_buf buf = {.data = words_room, .cap = sizeof words_room};
    approval_words_hidden(&buf, &post);
    return core_str_eq((core_str_t){words_room, buf.used},
                       core_str_from_cstr("the event is hidden in the calendar, but this post is still online. To take it down, delete it there by hand,"
                                          " then call withdraw and do what its answer says"));
}

static void t_a_message_simple_cannot_delete_is_deleted_by_hand(ctest_t *test) {
    memset(&words_content, 0, sizeof words_content);
    words_content.channels[0].has_desc = 1;
    words_content.channels[0].desc.mode = EDITORIAL_MODE_API;
    words_content.channels[0].desc.flags = EDITORIAL_CHAN_CAN_DELETE;
    CHECK(test, !words_hidden_by_hand("", 0));
    CHECK(test, words_hidden_by_hand("42", 0));
    CHECK(test, words_hidden_by_hand("", 1));
    words_content.channels[0].desc.flags = 0;
    CHECK(test, words_hidden_by_hand("", 0));
}

static void words_show(posting_view_buf *buf, const approval_words_post *post, core_str_t text) {
    const bool is_open = approval_words_show_top(buf, post, text);
    rigor_require(!is_open || strstr(buf->data, "content_hash: none") == NULL);
    approval_words_show_rest(buf, post, false);
}

static bool words_promise_a_change(pub_follow_next next) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {5};
    static const char STAYS[] = "online: this post was withdrawn and its message is still online.";
    const approval_words_post post = {.content = &words_content, .post_id = post_id, .event_id = words_content.posts[0].event_id, .next = next,
                                      .revision = 2, .channel = 1, .state = EDITORIAL_POST_DRAFT,
                                      .will = {.kind = APPROVAL_WORDS_CHANGES}};
    posting_view_buf buf = {.data = words_room, .cap = sizeof words_room - 1u};
    memset(words_room, 0, sizeof words_room);
    words_show(&buf, &post, (core_str_t){NULL, 0});
    return strstr(words_room, STAYS) != NULL && strstr(words_room, "the text changes the live message") != NULL;
}

static void t_only_a_message_simple_can_change_is_promised_a_change(ctest_t *test) {
    pub_follow_next next = {.is_withdrawn = 1, .withdrawn_for = EDITORIAL_FOLLOW_ALERT_PERSON};
    posting_content_post *post = &words_content.posts[0];
    memset(&words_content, 0, sizeof words_content);
    words_content.channels[0] = (posting_content_channel){.has_desc = 1, .desc = {.flags = EDITORIAL_CHAN_CAN_EDIT, .mode = EDITORIAL_MODE_API}};
    *post = (posting_content_post){.post_id = {5}, .revision = 2, .text_bytes = 4, .channel = 1, .state = EDITORIAL_POST_DRAFT, .lang = {'e', 'n'},
                                   .older_live = 1, .used = 1, .text = "Text"};
    posting_approval_mark_no_event(post->event_id);
    CHECK(test, words_promise_a_change(next));
    next.is_moved = 1;
    CHECK(test, !words_promise_a_change(next));
    next.is_moved = 0;
    next.typed = core_str_from_cstr("42");
    CHECK(test, !words_promise_a_change(next));
    CHECK(test, strstr(words_room, "is still online. To end it, ") != NULL);
}

static const char *words_sheet_of(uint8_t state, const char *text) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {5};
    const approval_words_post post = {.content = &words_content, .post_id = post_id, .event_id = words_content.posts[0].event_id,
                                      .revision = 2, .channel = 1, .state = state};
    posting_view_buf buf = {.data = words_room, .cap = sizeof words_room - 1u};
    memset(words_room, 0, sizeof words_room);
    words_show(&buf, &post, core_str_from_cstr(text));
    return strchr(words_room, '\n') != NULL ? strchr(words_room, '\n') + 1 : "no line";
}

static void words_open_one(void) {
    memset(&words_content, 0, sizeof words_content);
    words_content.posts[0] = (posting_content_post){.post_id = {5}, .revision = 2, .text_bytes = 4, .channel = 1, .state = EDITORIAL_POST_DRAFT,
                                                    .lang = {'e', 'n'}, .used = 1, .text = "Text"};
    posting_approval_mark_no_event(words_content.posts[0].event_id);
}

static void t_a_sign_nobody_sees_is_named_right_under_the_hash(ctest_t *test) {
    static const uint8_t NAMED[] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_SCHEDULED_STATE};
    static const uint8_t SILENT[] = {EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_REJECTED_STATE, EDITORIAL_POST_WITHDRAWN_STATE};
    static const char LINE[] = "unseen: a tab in line 1 after \"free\"; it goes out as it is. To take it out, call edit with the text without it.\nbutton: ";
    words_open_one();
    for (size_t row = 0; row < sizeof NAMED; row++) {
        CHECK(test, strncmp(words_sheet_of(NAMED[row], "free\tdrinks"), LINE, sizeof LINE - 1u) == 0);
        CHECK(test, strncmp(words_room, "content_hash: ", 14u) == 0 && strncmp(words_room, "content_hash: none", 18u) != 0);
        CHECK(test, strncmp(words_sheet_of(NAMED[row], "free drinks"), "button: ", 8u) == 0);
    }
    for (size_t row = 0; row < sizeof SILENT; row++) {
        CHECK(test, strstr(words_sheet_of(SILENT[row], "free\tdrinks"), "unseen") == NULL);
    }
}

static void t_a_sign_nobody_sees_is_named_before_an_approval_again(ctest_t *test) {
    static const uint8_t AGAIN[] = {POSTING_APPROVAL_SETUP_CHANGED, POSTING_APPROVAL_NO_ROUTE, POSTING_APPROVAL_OLD_CAME};
    static const char LINE[] = "unseen: a tab in line 1 after \"free\", and 1 more; they go out as they are.";
    static posting_content_approval found;
    words_open_one();
    words_content.posts[0].state = EDITORIAL_POST_STALE_STATE;
    for (size_t row = 0; row < sizeof AGAIN; row++) {
        words_content.posts[0].lost_why = AGAIN[row];
        CHECK(test, posting_content_approval_of(&words_content, words_content.posts[0].post_id, &found) && found.approve_again == 1u);
        CHECK(test, strncmp(words_sheet_of(EDITORIAL_POST_STALE_STATE, "free\tdri\xe2\x80\xaenks"), LINE, sizeof LINE - 1u) == 0);
        CHECK(test, strncmp(words_sheet_of(EDITORIAL_POST_STALE_STATE, "free drinks"), "button: ", 8u) == 0);
    }
    words_content.posts[0].lost_why = POSTING_APPROVAL_CONTENT_CHANGED;
    CHECK(test, posting_content_approval_of(&words_content, words_content.posts[0].post_id, &found) && found.approve_again == 0u);
    CHECK(test, strstr(words_sheet_of(EDITORIAL_POST_STALE_STATE, "free\tdrinks"), "unseen") == NULL);
}

static bool words_of_a_cancelled_event(uint8_t state, uint8_t withdrawn_for, const char *needle) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {5};
    const approval_words_post post = {.content = &words_content, .post_id = post_id, .event_id = words_content.posts[0].event_id,
                                      .next = {.is_withdrawn = 1, .withdrawn_for = withdrawn_for}, .revision = 2, .channel = 1, .state = state,
                                      .reason = state == EDITORIAL_POST_WITHDRAWN_STATE ? EDITORIAL_WITHDRAW_EVENT_CANCELLED : 0};
    posting_view_buf buf = {.data = words_room, .cap = sizeof words_room - 1u};
    memset(words_room, 0, sizeof words_room);
    words_show(&buf, &post, (core_str_t){NULL, 0});
    return strstr(words_room, needle) != NULL;
}

static void t_only_a_person_is_said_to_have_withdrawn_a_post(ctest_t *test) {
    CHECK(test, words_of_a_cancelled_event(EDITORIAL_POST_DRAFT, EDITORIAL_FOLLOW_ALERT_PERSON, "online: this post was withdrawn and its message"));
    CHECK(test, words_of_a_cancelled_event(EDITORIAL_POST_DRAFT, EDITORIAL_FOLLOW_ALERT_CANCELLED, "online: the event was cancelled, and the message"));
    CHECK(test, words_of_a_cancelled_event(EDITORIAL_POST_DRAFT, EDITORIAL_FOLLOW_ALERT_REMOVED, "online: the event was removed, and the message"));
    CHECK(test, words_of_a_cancelled_event(EDITORIAL_POST_DRAFT, EDITORIAL_FOLLOW_ALERT_PLACE_MOVED, "online: this post is to be taken down, and"));
    CHECK(test, strstr(words_room, "withdrawn") == NULL);
    CHECK(test, !words_of_a_cancelled_event(EDITORIAL_POST_WITHDRAWN_STATE, EDITORIAL_FOLLOW_ALERT_CANCELLED, " To end it, "));
}

static bool words_quiet_says(uint8_t state, uint8_t why, uint8_t all_quiet, const char *expected) {
    posting_view_buf buf = {.data = words_room, .cap = sizeof words_room - 1u};
    approval_words_case item = {.lead = "", .content = &words_content, .why = why,
                                .state = state, .all_quiet = all_quiet};
    memset(words_room, 0, sizeof words_room);
    approval_words_say(&buf, &item);
    return strstr(words_room, expected) != NULL;
}

static void t_all_days_quiet_omits_schedule(ctest_t *test) {
    CHECK(test, words_quiet_says(EDITORIAL_POST_DRAFT, POSTING_APPROVAL_CONTENT_CHANGED, 1u,
                                 "call edit, then approve; every day left before the event is a quiet day."));
    CHECK(test, strstr(words_room, "schedule") == NULL);
    CHECK(test, words_quiet_says(EDITORIAL_POST_DRAFT, POSTING_APPROVAL_SETUP_CHANGED, 1u,
                                 "approve it again; every day left before the event is a quiet day."));
    CHECK(test, strstr(words_room, "schedule") == NULL);
    CHECK(test, words_quiet_says(EDITORIAL_POST_APPROVED_STATE, POSTING_APPROVAL_CONTENT_CHANGED, 1u,
                                 "call withdraw, then edit, then approve; every day left before the event is a quiet day."));
    CHECK(test, strstr(words_room, "schedule") == NULL);
    CHECK(test, words_quiet_says(EDITORIAL_POST_DRAFT, POSTING_APPROVAL_CONTENT_CHANGED, 0u, "then schedule."));
}

static void t_withdrawn_hidden_event_names_publish_first(ctest_t *test) {
    words_found = (posting_content_approval){.event_why = POSTING_APPROVAL_EVENT_NOT_PUBLIC, .phase = POSTING_PHASE_AHEAD};
    CHECK_EQ_U64(test, approval_words_why(&words_found, EDITORIAL_POST_WITHDRAWN_STATE), POSTING_APPROVAL_EVENT_NOT_PUBLIC);
    CHECK(test, words_quiet_says(EDITORIAL_POST_WITHDRAWN_STATE, POSTING_APPROVAL_EVENT_NOT_PUBLIC, 0u,
                                 "Publish it there first."));
    CHECK(test, strstr(words_room, "approve") == NULL && strstr(words_room, "schedule") == NULL);
}

static void t_event_over_names_no_call(ctest_t *test) {
    CHECK(test, words_quiet_says(EDITORIAL_POST_DRAFT, POSTING_APPROVAL_EVENT_OVER, 0u,
                                 "the event is over. Nothing goes out for it."));
    CHECK(test, strstr(words_room, "edit") == NULL && strstr(words_room, "approve") == NULL);
    CHECK(test, strstr(words_room, "schedule") == NULL);
}

static void t_quiet_days_cover_pictures_and_edit(ctest_t *test) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {5};
    const approval_words_post post = {.content = &words_content, .post_id = post_id, .channel = 1,
                                      .state = EDITORIAL_POST_SCHEDULED_STATE};
    posting_view_buf buf = {.data = words_room, .cap = sizeof words_room - 1u};
    CHECK(test, words_quiet_says(EDITORIAL_POST_DRAFT, POSTING_APPROVAL_PICTURES_OVER, 1u,
                                 "; every day left before the event is a quiet day."));
    words_open_one();
    words_content.posts[0].state = EDITORIAL_POST_SCHEDULED_STATE;
    memset(words_room, 0, sizeof words_room);
    CHECK(test, approval_words_closed_for_edit_quiet(&buf, &post, true));
    CHECK_EQ_STR(test, words_room, "Not changed: this post is approved. To change it, call withdraw, then edit, approve;"
                                   " every day left before the event is a quiet day.");
}

CTEST_SUITE("approval_words",
            {"withdrawn_hidden_event_names_publish_first", t_withdrawn_hidden_event_names_publish_first},
            {"event_over_names_no_call", t_event_over_names_no_call},
            {"all_days_quiet_omits_schedule", t_all_days_quiet_omits_schedule},
            {"a_sign_nobody_sees_is_named_right_under_the_hash", t_a_sign_nobody_sees_is_named_right_under_the_hash},
            {"a_sign_nobody_sees_is_named_before_an_approval_again", t_a_sign_nobody_sees_is_named_before_an_approval_again},
            {"only_a_person_is_said_to_have_withdrawn_a_post", t_only_a_person_is_said_to_have_withdrawn_a_post},
            {"only_a_message_simple_can_change_is_promised_a_change", t_only_a_message_simple_can_change_is_promised_a_change},
            {"an_older_message_that_came_is_changed_by_a_new_approval", t_an_older_message_that_came_is_changed_by_a_new_approval},
            {"a_new_text_beside_the_old_post_is_not_planned", t_a_new_text_beside_the_old_post_is_not_planned},
            {"the_end_of_an_event_outweighs_its_start", t_the_end_of_an_event_outweighs_its_start},
            {"a_message_simple_cannot_delete_is_deleted_by_hand", t_a_message_simple_cannot_delete_is_deleted_by_hand},
            {"a_lost_place_is_not_called_a_change", t_a_lost_place_is_not_called_a_change},
            {"a_moved_event_names_both_times", t_a_moved_event_names_both_times},
            {"a_changed_address_names_both_addresses", t_a_changed_address_names_both_addresses},
            {"cancelled_and_removed_read_differently", t_cancelled_and_removed_read_differently},
            {"every_cause_has_its_own_words", t_every_cause_has_its_own_words},
            {"the_shown_cause_follows_the_state_of_the_post", t_the_shown_cause_follows_the_state_of_the_post},
            {"pictures_that_cannot_go_out_are_named", t_pictures_that_cannot_go_out_are_named},
            {"a_picture_of_the_wrong_form_names_the_way", t_a_picture_of_the_wrong_form_names_the_way},
            {"a_format_nobody_documents_names_the_picture_form", t_a_format_nobody_documents_names_the_picture_form},
            {"the_form_is_asked_for_the_address_that_goes_out", t_the_form_is_asked_for_the_address_that_goes_out},
            {"pictures_come_after_every_other_cause", t_pictures_come_after_every_other_cause},
            {"the_button_line_says_why_there_is_none", t_the_button_line_says_why_there_is_none},
            {"quiet_days_cover_pictures_and_edit", t_quiet_days_cover_pictures_and_edit})
