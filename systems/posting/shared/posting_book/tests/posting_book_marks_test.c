#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_book/posting_book.h"

static posting_book_post marks_posts[POSTING_BOOK_POSTS];
static posting_book_pub marks_pubs[POSTING_BOOK_PUBS];
static const uint8_t MARKS_POST[POSTING_BOOK_ID_BYTES] = {9};
static const uint8_t MARKS_OTHER[POSTING_BOOK_ID_BYTES] = {8};
static const uint8_t MARKS_PUB[POSTING_BOOK_ID_BYTES] = {5};
static const uint8_t MARKS_NEW[POSTING_BOOK_ID_BYTES] = {6};

static void marks_fill(void) {
    memset(marks_posts, 0, sizeof marks_posts);
    memset(marks_pubs, 0, sizeof marks_pubs);
    marks_posts[3] = (posting_book_post){.post_id = {9}, .revision = 2, .used = 1, .image_count = 1, .is_live = 1};
    marks_pubs[4] = (posting_book_pub){.pub_id = {5}, .post_id = {9}, .revision = 2, .used = 1, .has_picture = 1, .due_utc = 100,
                                       .state = POSTING_BOOK_PUB_LIVE, .mode = POSTING_BOOK_MODE_API};
}

static void t_marks_a_withdrawn_post_stays_where_nothing_can_be_deleted(ctest_t *test) {
    marks_fill();
    posting_book_end_live(&marks_posts[3], true);
    CHECK_EQ_U64(test, marks_posts[3].older_live, POSTING_BOOK_LIVE_KEPT);
    CHECK_EQ_U64(test, marks_posts[3].is_live, 0);
    posting_book_end_live(&marks_posts[3], true);
    CHECK_EQ_U64(test, marks_posts[3].older_live, POSTING_BOOK_LIVE_KEPT);
    marks_posts[3].older_live = 0;
    posting_book_end_live(&marks_posts[3], true);
    CHECK_EQ_U64(test, marks_posts[3].older_live, 0);
}

static void t_marks_a_message_on_the_way_out_counts_until_it_is_gone(ctest_t *test) {
    marks_fill();
    posting_book_end_live(&marks_posts[3], false);
    CHECK(test, marks_posts[3].is_live == 0 && marks_posts[3].older_live == POSTING_BOOK_LIVE_LEAVING);
    marks_pubs[4].is_final = 1;
    posting_book_note_live(marks_posts, &marks_pubs[4]);
    CHECK(test, marks_posts[3].is_live == 0 && marks_posts[3].older_live == POSTING_BOOK_LIVE_LEAVING);
    posting_book_start_revision(&marks_posts[3], MARKS_POST);
    CHECK_EQ_U64(test, marks_posts[3].older_live, POSTING_BOOK_LIVE_LEAVING);
    posting_book_end_live(&marks_posts[3], true);
    CHECK_EQ_U64(test, marks_posts[3].older_live, POSTING_BOOK_LIVE_LEAVING);
    marks_fill();
    posting_book_end_live(&marks_posts[3], false);
    posting_book_take_offline(marks_posts, marks_pubs, MARKS_POST, 2);
    CHECK_EQ_U64(test, marks_posts[3].older_live, 0);
    posting_book_end_live(&marks_posts[3], false);
    CHECK_EQ_U64(test, marks_posts[3].older_live, 0);
}

static void t_marks_a_newer_message_beside_one_on_the_way_out_can_be_corrected(ctest_t *test) {
    marks_fill();
    posting_book_end_live(&marks_posts[3], false);
    posting_book_note_live(marks_posts, &marks_pubs[4]);
    CHECK(test, marks_posts[3].is_live == 1 && marks_posts[3].older_live == POSTING_BOOK_LIVE_LEAVING);
    posting_book_start_revision(&marks_posts[3], MARKS_POST);
    CHECK_EQ_U64(test, marks_posts[3].older_live, 1);
}

static void t_marks_a_late_correction_brings_no_message_back(ctest_t *test) {
    marks_fill();
    posting_book_still_leaving(marks_posts, MARKS_POST);
    CHECK_EQ_U64(test, marks_posts[3].is_live, 1);
    marks_posts[3].older_live = POSTING_BOOK_LIVE_LEAVING;
    posting_book_still_leaving(marks_posts, MARKS_OTHER);
    CHECK_EQ_U64(test, marks_posts[3].is_live, 1);
    posting_book_still_leaving(marks_posts, MARKS_POST);
    CHECK(test, marks_posts[3].is_live == 0 && marks_posts[3].older_live == POSTING_BOOK_LIVE_LEAVING);
}

static void t_marks_a_deletion_of_an_old_message_is_no_way_out_for_the_newer_one(ctest_t *test) {
    marks_fill();
    posting_book_note_leaving(marks_posts, marks_pubs, &(posting_book_send){.post_id = MARKS_POST, .revision = 1});
    CHECK(test, marks_posts[3].is_live == 1 && marks_posts[3].older_live == 0);
    posting_book_note_leaving(marks_posts, marks_pubs, &(posting_book_send){.post_id = MARKS_POST, .revision = 2});
    CHECK(test, marks_posts[3].is_live == 0 && marks_posts[3].older_live == POSTING_BOOK_LIVE_LEAVING);
}

static void t_marks_a_deletion_of_an_old_message_keeps_the_newer_one_online(ctest_t *test) {
    marks_fill();
    marks_posts[3].older_live = 1;
    posting_book_take_offline(marks_posts, marks_pubs, MARKS_POST, 1);
    CHECK(test, marks_posts[3].is_live == 1 && marks_posts[3].older_live == 1);
    posting_book_take_offline(marks_posts, marks_pubs, MARKS_OTHER, 2);
    CHECK(test, marks_posts[3].is_live == 1 && marks_posts[3].older_live == 1);
    posting_book_take_offline(marks_posts, marks_pubs, MARKS_POST, 2);
    CHECK(test, marks_posts[3].is_live == 0 && marks_posts[3].older_live == 0);
}

static void t_marks_only_what_was_online_may_be_there_twice(ctest_t *test) {
    marks_fill();
    marks_posts[3].is_live = 0;
    posting_book_note_told_gone(marks_posts, MARKS_POST);
    CHECK_EQ_U64(test, marks_posts[3].sent_again, 0);
    marks_posts[3].older_live = 1;
    posting_book_note_told_gone(marks_posts, MARKS_POST);
    CHECK_EQ_U64(test, marks_posts[3].sent_again, 1);
    marks_fill();
    marks_pubs[4].revision = 1;
    posting_book_note_again(marks_posts, &marks_pubs[4]);
    CHECK_EQ_U64(test, marks_posts[3].sent_again, 0);
    marks_pubs[4].revision = 2;
    posting_book_note_again(marks_posts, &marks_pubs[4]);
    CHECK_EQ_U64(test, marks_posts[3].sent_again, 1);
}

static void t_marks_the_picture_is_the_one_of_the_message(ctest_t *test) {
    marks_fill();
    CHECK_EQ_U64(test, posting_book_sends_picture(marks_posts, MARKS_POST, 2), 1);
    CHECK_EQ_U64(test, posting_book_sends_picture(marks_posts, MARKS_POST, 1), 0);
    marks_posts[3].image_count = 0;
    CHECK_EQ_U64(test, posting_book_sends_picture(marks_posts, MARKS_POST, 2), 0);
    CHECK_EQ_U64(test, posting_book_picture_online(marks_posts, marks_pubs, MARKS_PUB, MARKS_POST), 1);
    CHECK_EQ_U64(test, posting_book_picture_online(marks_posts, marks_pubs, MARKS_NEW, MARKS_POST), 0);
    marks_posts[3].live_picture = 1;
    CHECK_EQ_U64(test, posting_book_picture_online(marks_posts, marks_pubs, MARKS_NEW, MARKS_POST), 1);
    CHECK_EQ_U64(test, posting_book_picture_online(marks_posts, marks_pubs, MARKS_NEW, MARKS_OTHER), 0);
}

static void t_marks_a_planned_publication_keeps_what_was_sent_only_as_itself(ctest_t *test) {
    posting_book_new_pub send = {.pub_id = MARKS_PUB, .post_id = MARKS_POST, .due_utc = 200, .order = 7, .revision = 3, .channel = 2,
                                 .mode = POSTING_BOOK_MODE_API};
    marks_fill();
    marks_pubs[4].sent.known = POSTING_BOOK_SENT_TEXT;
    marks_pubs[4].state = POSTING_BOOK_PUB_UNKNOWN;
    CHECK(test, posting_book_start_pub(&marks_pubs[4], &send));
    CHECK_EQ_U64(test, marks_pubs[4].sent.known, POSTING_BOOK_SENT_TEXT);
    CHECK_EQ_U64(test, marks_pubs[4].state, POSTING_BOOK_PUB_DUE);
    CHECK_EQ_I64(test, marks_pubs[4].due_utc, 200);
    CHECK_EQ_U64(test, marks_pubs[4].order, 7);
    CHECK_EQ_U64(test, marks_pubs[4].revision, 3);
    CHECK_EQ_U64(test, marks_pubs[4].channel, 2);
    CHECK_EQ_U64(test, marks_pubs[4].has_picture, 0);
    CHECK_EQ_U64(test, marks_pubs[4].used, 1);
    CHECK_EQ_U64(test, marks_pubs[4].mode, POSTING_BOOK_MODE_API);
    CHECK(test, !posting_book_start_pub(&marks_pubs[4], &send));
    CHECK_EQ_U64(test, marks_pubs[4].sent.known, 0);
    marks_pubs[4].sent.known = POSTING_BOOK_SENT_TEXT;
    send.due_utc = 0;
    CHECK(test, posting_book_start_pub(&marks_pubs[4], &send));
    send.pub_id = MARKS_NEW;
    CHECK(test, !posting_book_start_pub(&marks_pubs[4], &send));
    CHECK_EQ_U64(test, marks_pubs[4].sent.known, 0);
    CHECK(test, memcmp(marks_pubs[4].pub_id, MARKS_NEW, sizeof MARKS_NEW) == 0);
}

static void t_marks_a_draft_fills_the_whole_row(ctest_t *test) {
    static const char images[POSTING_BOOK_IMAGES_BYTES] = "poster";
    posting_book_new_post draft = {.post_id = MARKS_POST, .event_id = MARKS_OTHER, .images = images, .lang = "bg",
                                   .text = (const unsigned char *)"Text", .event_start_utc = 300, .order = 11, .revision = 3,
                                   .text_bytes = 4, .channel = 2, .brand = 1, .kind = 4, .image_count = 1};
    const posting_book_post *post = &marks_posts[3];
    marks_fill();
    posting_book_start_post(&marks_posts[3], &draft);
    CHECK_EQ_U64(test, post->used, 1);
    CHECK_EQ_U64(test, post->state, POSTING_BOOK_POST_DRAFT);
    CHECK_EQ_U64(test, post->older_live, 1);
    CHECK_EQ_U64(test, post->is_live, 0);
    CHECK(test, memcmp(post->post_id, MARKS_POST, sizeof MARKS_POST) == 0);
    CHECK(test, memcmp(post->event_id, MARKS_OTHER, sizeof MARKS_OTHER) == 0);
    CHECK_EQ_I64(test, post->event_start_utc, 300);
    CHECK_EQ_U64(test, post->order, 11);
    CHECK_EQ_U64(test, post->revision, 3);
    CHECK_EQ_U64(test, post->text_bytes, 4);
    CHECK_EQ_U64(test, post->channel, 2);
    CHECK_EQ_U64(test, post->brand, 1);
    CHECK_EQ_U64(test, post->kind, 4);
    CHECK_EQ_U64(test, post->image_count, 1);
    CHECK(test, memcmp(post->lang, "bg", 2) == 0);
    CHECK(test, memcmp(post->images, images, sizeof images) == 0);
    CHECK(test, memcmp(post->text, "Text", 5) == 0);
}

static uint8_t marks_after_withdrawal(posting_book_pub change) {
    marks_fill();
    change.post_id[0] = change.post_id[0] == 0 ? MARKS_POST[0] : change.post_id[0];
    marks_pubs[4] = change;
    posting_book_note_withdrawn(marks_pubs, &(posting_book_send){.post_id = MARKS_POST, .revision = 2}, 3);
    return marks_pubs[4].sent.withdrawn_for;
}

static void t_marks_only_a_send_on_its_way_is_noted_as_withdrawn(ctest_t *test) {
    CHECK_EQ_U64(test, marks_after_withdrawal((posting_book_pub){.used = 1, .due_utc = 100, .revision = 2, .state = POSTING_BOOK_PUB_IN_FLIGHT}), 3);
    CHECK_EQ_U64(test, marks_after_withdrawal((posting_book_pub){.used = 1, .due_utc = 100, .revision = 1, .state = POSTING_BOOK_PUB_UNKNOWN}), 3);
    CHECK_EQ_U64(test, marks_after_withdrawal((posting_book_pub){.used = 0, .due_utc = 100, .revision = 2, .state = POSTING_BOOK_PUB_IN_FLIGHT}), 0);
    CHECK_EQ_U64(test, marks_after_withdrawal((posting_book_pub){.used = 1, .due_utc = 0, .revision = 2, .state = POSTING_BOOK_PUB_IN_FLIGHT}), 0);
    CHECK_EQ_U64(test, marks_after_withdrawal((posting_book_pub){.used = 1, .due_utc = 100, .revision = 3, .state = POSTING_BOOK_PUB_IN_FLIGHT}), 0);
    CHECK_EQ_U64(test, marks_after_withdrawal((posting_book_pub){.used = 1, .due_utc = 100, .revision = 2, .state = POSTING_BOOK_PUB_LIVE}), 0);
    CHECK_EQ_U64(test, marks_after_withdrawal((posting_book_pub){.used = 1, .is_final = 1, .due_utc = 100, .revision = 2}), 0);
    CHECK_EQ_U64(test, marks_after_withdrawal((posting_book_pub){.used = 1, .post_id = {8}, .due_utc = 100, .revision = 2}), 0);
}

static uint8_t marks_handed(posting_book_pub row, uint8_t channel) {
    marks_fill();
    marks_pubs[7] = row;
    posting_book_note_handed(marks_pubs, channel);
    return marks_pubs[7].is_handed;
}

static void t_marks_what_waits_at_the_switch_is_handed_over(ctest_t *test) {
    const posting_book_new_pub again = {.pub_id = MARKS_PUB, .post_id = MARKS_POST, .due_utc = 200, .revision = 2, .channel = 3, .mode = POSTING_BOOK_MODE_API};
    CHECK_EQ_U64(test, marks_handed((posting_book_pub){.used = 1, .channel = 3, .state = POSTING_BOOK_PUB_DUE}, 3), 1);
    CHECK_EQ_U64(test, marks_handed((posting_book_pub){.used = 1, .channel = 3, .state = POSTING_BOOK_PUB_IN_FLIGHT}, 3), 1);
    CHECK_EQ_U64(test, marks_handed((posting_book_pub){.used = 1, .channel = 3, .state = POSTING_BOOK_PUB_LIVE}, 3), 0);
    CHECK_EQ_U64(test, marks_handed((posting_book_pub){.used = 1, .channel = 2, .state = POSTING_BOOK_PUB_DUE}, 3), 0);
    CHECK_EQ_U64(test, marks_handed((posting_book_pub){.used = 0, .channel = 3, .state = POSTING_BOOK_PUB_DUE}, 3), 0);
    (void)marks_handed((posting_book_pub){.used = 1, .channel = 3, .state = POSTING_BOOK_PUB_DUE}, 3);
    (void)posting_book_start_pub(&marks_pubs[7], &again);
    CHECK_EQ_U64(test, marks_pubs[7].is_handed, 0);
}

static void t_marks_a_plan_whose_time_came_by_hand_is_kept_back(ctest_t *test) {
    const posting_channel_mode_change back = {.now_utc = 100, .was = POSTING_CHANNEL_MODE_MANUAL, .now = POSTING_CHANNEL_MODE_API};
    posting_book_post *post = &marks_posts[3];
    marks_fill();
    post->channel = 2;
    posting_book_plan(post, 101);
    CHECK_EQ_U64(test, post->state, POSTING_BOOK_POST_SCHEDULED);
    posting_book_keep_back(marks_posts, 2, &back);
    CHECK_EQ_U64(test, post->is_kept_back, 0);
    posting_book_plan(post, 100);
    posting_book_keep_back(marks_posts, 1, &back);
    CHECK_EQ_U64(test, post->is_kept_back, 0);
    posting_book_keep_back(marks_posts, 2, &back);
    CHECK_EQ_U64(test, post->is_kept_back, 1);
    posting_book_plan(post, 100);
    CHECK_EQ_U64(test, post->is_kept_back, 0);
    post->state = POSTING_BOOK_POST_WITHDRAWN;
    posting_book_keep_back(marks_posts, 2, &back);
    CHECK_EQ_U64(test, post->is_kept_back, 0);
}

CTEST_SUITE("posting_book_marks",
            {"a_plan_whose_time_came_by_hand_is_kept_back", t_marks_a_plan_whose_time_came_by_hand_is_kept_back},
            {"what_waits_at_the_switch_is_handed_over", t_marks_what_waits_at_the_switch_is_handed_over},
            {"only_a_send_on_its_way_is_noted_as_withdrawn", t_marks_only_a_send_on_its_way_is_noted_as_withdrawn},
            {"a_withdrawn_post_stays_where_nothing_can_be_deleted", t_marks_a_withdrawn_post_stays_where_nothing_can_be_deleted},
            {"a_message_on_the_way_out_counts_until_it_is_gone", t_marks_a_message_on_the_way_out_counts_until_it_is_gone},
            {"a_newer_message_beside_one_on_the_way_out_can_be_corrected", t_marks_a_newer_message_beside_one_on_the_way_out_can_be_corrected},
            {"a_late_correction_brings_no_message_back", t_marks_a_late_correction_brings_no_message_back},
            {"a_deletion_of_an_old_message_is_no_way_out_for_the_newer_one",
             t_marks_a_deletion_of_an_old_message_is_no_way_out_for_the_newer_one},
            {"a_deletion_of_an_old_message_keeps_the_newer_one_online", t_marks_a_deletion_of_an_old_message_keeps_the_newer_one_online},
            {"only_what_was_online_may_be_there_twice", t_marks_only_what_was_online_may_be_there_twice},
            {"the_picture_is_the_one_of_the_message", t_marks_the_picture_is_the_one_of_the_message},
            {"a_planned_publication_keeps_what_was_sent_only_as_itself", t_marks_a_planned_publication_keeps_what_was_sent_only_as_itself},
            {"a_draft_fills_the_whole_row", t_marks_a_draft_fills_the_whole_row})
