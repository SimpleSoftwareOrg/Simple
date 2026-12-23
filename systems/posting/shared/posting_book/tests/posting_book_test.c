#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_book/posting_book.h"

enum { BOOK_TEST_APPROVED = 3, BOOK_TEST_LIVE = 3 };

static posting_book_post book_test_posts[POSTING_BOOK_POSTS];
static posting_book_pub book_test_pubs[POSTING_BOOK_PUBS];
static uint8_t book_test_id[POSTING_BOOK_ID_BYTES];

static const uint8_t *book_test_id_of(uint32_t number) {
    memset(book_test_id, 0, sizeof book_test_id);
    memcpy(book_test_id, &number, sizeof number);
    book_test_id[15] = 1;
    return book_test_id;
}

static void book_test_fill(void) {
    memset(book_test_posts, 0, sizeof book_test_posts);
    memset(book_test_pubs, 0, sizeof book_test_pubs);
    for (uint32_t slot = 0; slot < POSTING_BOOK_POSTS; slot++) {
        memcpy(book_test_posts[slot].post_id, book_test_id_of(slot), POSTING_BOOK_ID_BYTES);
        memcpy(book_test_pubs[slot].pub_id, book_test_id_of(slot), POSTING_BOOK_ID_BYTES);
        memcpy(book_test_pubs[slot].post_id, book_test_id_of(slot), POSTING_BOOK_ID_BYTES);
        book_test_posts[slot].order = 1000u - slot;
        book_test_pubs[slot].final_order = 1000u - slot;
        book_test_posts[slot].state = BOOK_TEST_APPROVED;
        book_test_pubs[slot].state = BOOK_TEST_LIVE;
        book_test_posts[slot].used = 1;
        book_test_pubs[slot].used = 1;
        book_test_pubs[slot].is_final = 1;
    }
}

static uint32_t book_test_new_post(void) {
    return posting_book_place_post(book_test_posts, book_test_pubs, book_test_id_of(9999));
}

static uint32_t book_test_new_pub(void) {
    return posting_book_place_pub(book_test_pubs, book_test_id_of(9999));
}

static void t_book_keeps_a_known_row_and_takes_a_free_one(ctest_t *test) {
    book_test_fill();
    CHECK_EQ_U64(test, posting_book_place_post(book_test_posts, book_test_pubs, book_test_id_of(7)), 7);
    CHECK_EQ_U64(test, posting_book_place_pub(book_test_pubs, book_test_id_of(8)), 8);
    CHECK(test, posting_book_find_post(book_test_posts, book_test_id_of(9999)) >= POSTING_BOOK_POSTS);
    CHECK(test, posting_book_find_pub(book_test_pubs, book_test_id_of(9999)) >= POSTING_BOOK_PUBS);
    book_test_posts[60].used = 0;
    book_test_pubs[61].used = 0;
    CHECK_EQ_U64(test, book_test_new_post(), 60);
    CHECK_EQ_U64(test, book_test_new_pub(), 61);
}

static void t_book_gives_the_oldest_ended_post_away_first(ctest_t *test) {
    static const uint8_t over[3] = {POSTING_BOOK_POST_STALE, POSTING_BOOK_POST_REJECTED, POSTING_BOOK_POST_WITHDRAWN};
    for (uint32_t index = 0; index < 3u; index++) {
        book_test_fill();
        CHECK_EQ_U64(test, book_test_new_post(), 127);
        book_test_posts[30].state = over[index];
        book_test_posts[40].state = over[index];
        CHECK_EQ_U64(test, book_test_new_post(), 40);
        book_test_pubs[40].is_final = 0;
        CHECK_EQ_U64(test, book_test_new_post(), 30);
    }
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) book_test_pubs[slot].is_final = 0;
    CHECK(test, book_test_new_post() >= POSTING_BOOK_POSTS);
}

static void t_book_gives_the_oldest_failed_send_away_first(ctest_t *test) {
    book_test_fill();
    CHECK_EQ_U64(test, book_test_new_pub(), 127);
    book_test_pubs[20].state = POSTING_BOOK_PUB_FAILED;
    book_test_pubs[21].state = POSTING_BOOK_PUB_FAILED;
    CHECK_EQ_U64(test, book_test_new_pub(), 21);
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) book_test_pubs[slot].is_final = 0;
    CHECK(test, book_test_new_pub() >= POSTING_BOOK_PUBS);
}

static void t_book_keeps_an_open_match_as_long_as_it_can(ctest_t *test) {
    book_test_fill();
    book_test_pubs[127].is_match = 1;
    book_test_pubs[126].is_match = 1;
    CHECK_EQ_U64(test, book_test_new_pub(), 125);
    book_test_pubs[30].state = POSTING_BOOK_PUB_FAILED;
    CHECK_EQ_U64(test, book_test_new_pub(), 30);
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        book_test_pubs[slot].state = BOOK_TEST_LIVE;
        book_test_pubs[slot].is_match = 1;
    }
    CHECK_EQ_U64(test, book_test_new_pub(), 127);
}

static void t_book_a_new_revision_keeps_what_is_online(ctest_t *test) {
    posting_book_post *post = &book_test_posts[5];
    book_test_fill();
    post->is_live = 1;
    post->live_picture = 1;
    post->earlier_why = 7;
    post->sent_again = 1;
    post->button_known = 1;
    post->text_bytes = 9;
    posting_book_start_revision(post, book_test_id_of(5));
    CHECK_EQ_U64(test, post->older_live, 1);
    CHECK_EQ_U64(test, (uint64_t)post->live_picture + post->button_known, 2);
    CHECK_EQ_U64(test, post->earlier_why, 7);
    CHECK_EQ_U64(test, post->sent_again, 1);
    CHECK_EQ_U64(test, (uint64_t)post->is_live + post->text_bytes + post->used, 0);
    book_test_fill();
    post->is_live = 1;
    post->sent_again = 1;
    posting_book_start_revision(post, book_test_id_of(6));
    CHECK_EQ_U64(test, (uint64_t)post->older_live + post->sent_again, 0);
}

static void t_book_finds_a_post_only_with_its_revision(ctest_t *test) {
    book_test_fill();
    book_test_posts[12].revision = 3;
    CHECK_EQ_U64(test, posting_book_find_revision(book_test_posts, book_test_id_of(12), 3), 12);
    CHECK(test, posting_book_find_revision(book_test_posts, book_test_id_of(12), 2) >= POSTING_BOOK_POSTS);
    CHECK(test, posting_book_find_revision(book_test_posts, book_test_id_of(9999), 0) >= POSTING_BOOK_POSTS);
}

static void t_book_counts_what_is_used_and_final(ctest_t *test) {
    posting_book_counts counts;
    book_test_fill();
    book_test_posts[1].used = 0;
    book_test_pubs[1].used = 0;
    book_test_pubs[2].is_final = 0;
    counts = posting_book_count(book_test_posts, book_test_pubs);
    CHECK_EQ_U64(test, counts.posts_used, 127);
    CHECK_EQ_U64(test, counts.pubs_used, 127);
    CHECK_EQ_U64(test, counts.pubs_final, 126);
}

static void t_book_notes_which_revision_is_online(ctest_t *test) {
    posting_book_pub *pub = &book_test_pubs[4];
    book_test_fill();
    book_test_posts[4].revision = 2;
    pub->has_picture = 1;
    pub->revision = 1;
    posting_book_note_live(book_test_posts, pub);
    CHECK_EQ_U64(test, book_test_posts[4].older_live, 1);
    CHECK_EQ_U64(test, book_test_posts[4].is_live, 0);
    CHECK_EQ_U64(test, book_test_posts[4].live_picture, 1);
    pub->revision = 2;
    posting_book_note_live(book_test_posts, pub);
    CHECK_EQ_U64(test, book_test_posts[4].is_live, 1);
    book_test_posts[4].older_live = 2;
    pub->revision = 1;
    posting_book_note_live(book_test_posts, pub);
    CHECK_EQ_U64(test, book_test_posts[4].older_live, 2);
}

static void t_book_a_number_replaces_the_whole_old_one(ctest_t *test) {
    posting_book_pub *pub = &book_test_pubs[4];
    char number[POSTING_BOOK_REMOTE_ID_MAX + 1];
    memset(number, '7', sizeof number);
    book_test_fill();
    posting_book_set_number(pub, number, POSTING_BOOK_REMOTE_ID_MAX);
    CHECK_EQ_U64(test, pub->remote_id_bytes, POSTING_BOOK_REMOTE_ID_MAX);
    posting_book_set_number(pub, number, POSTING_BOOK_REMOTE_ID_MAX + 1u);
    CHECK_EQ_U64(test, pub->remote_id_bytes, POSTING_BOOK_REMOTE_ID_MAX);
    posting_book_set_number(pub, "42", 2);
    CHECK_EQ_U64(test, pub->remote_id_bytes, 2);
    CHECK(test, memcmp(pub->remote_id, "42", 3) == 0);
    posting_book_set_number(pub, NULL, 0);
    CHECK_EQ_U64(test, (uint64_t)pub->remote_id_bytes + (uint64_t)(pub->remote_id[0] != 0), 0);
}

static void book_is_seen(posting_book_pub *pub, const char *number, uint8_t is_look) {
    const posting_book_seen seen = {.number = number, .number_bytes = (uint16_t)strlen(number), .is_look = is_look, .is_confirmed = is_look};
    posting_book_take_live(pub, &seen);
}

static void t_book_a_number_of_a_look_is_a_match(ctest_t *test) {
    posting_book_pub *pub = &book_test_pubs[4];
    book_test_fill();
    pub->state = POSTING_BOOK_PUB_UNKNOWN;
    pub->due_utc = 5;
    book_is_seen(pub, "", 1u);
    CHECK_EQ_U64(test, (uint64_t)pub->state + pub->is_match, POSTING_BOOK_PUB_LIVE);
    book_is_seen(pub, "42", 1u);
    CHECK_EQ_U64(test, pub->is_match, 1);
    book_is_seen(pub, "77", 1u);
    CHECK_EQ_MEM(test, pub->remote_id, pub->remote_id_bytes, "42", 2u);
    book_is_seen(pub, "942", 1u);
    CHECK_EQ_MEM(test, pub->remote_id, pub->remote_id_bytes, "42", 2u);
    book_is_seen(pub, "accounts/1/42", 1u);
    CHECK_EQ_U64(test, (uint64_t)pub->remote_id_bytes + pub->is_match, 14);
    book_is_seen(pub, "accounts/2/42", 1u);
    CHECK_EQ_MEM(test, pub->remote_id, pub->remote_id_bytes, "accounts/1/42", 13u);
    book_is_seen(pub, "77", 0u);
    CHECK_EQ_MEM(test, pub->remote_id, pub->remote_id_bytes, "77", 2u);
    CHECK_EQ_U64(test, pub->is_match, 0);
    CHECK_EQ_U64(test, pub->was_match, 1);
}

static void t_book_the_answer_to_a_change_is_no_match(ctest_t *test) {
    posting_book_pub *pub = &book_test_pubs[4];
    book_test_fill();
    pub->state = POSTING_BOOK_PUB_IN_FLIGHT;
    book_is_seen(pub, "42", 1u);
    CHECK_EQ_MEM(test, pub->remote_id, pub->remote_id_bytes, "42", 2u);
    CHECK_EQ_U64(test, (uint64_t)pub->is_match + pub->was_match, 0);
}

static void t_book_a_sent_number_is_no_match_and_a_refused_one_stays_closed(ctest_t *test) {
    posting_book_pub *pub = &book_test_pubs[4];
    book_test_fill();
    pub->state = POSTING_BOOK_PUB_IN_FLIGHT;
    pub->is_sent_number = 1u;
    book_is_seen(pub, "42", 1u);
    CHECK_EQ_U64(test, (uint64_t)pub->is_match + pub->was_match, 0);
    pub->is_closed = 1u;
    book_is_seen(pub, "42", 1u);
    CHECK_EQ_U64(test, pub->is_closed, 0);
    pub->is_closed = 1u;
    pub->is_refused = 1u;
    book_is_seen(pub, "42", 1u);
    CHECK_EQ_U64(test, pub->is_closed, 1);
}

static void t_book_names_the_place_of_a_send_only_when_it_is_known(ctest_t *test) {
    posting_book_pub *pub = &book_test_pubs[6];
    const posting_route_ids place = {.present = 1u, .count = 1u, .channel = 1u, .items = {{.kind = 1u, .len = 2u, .value = "42"}}};
    const posting_book_words words = {.place = &place};
    book_test_fill();
    CHECK(test, posting_book_sent_place(NULL) == NULL);
    CHECK(test, posting_book_sent_place(pub) == NULL);
    pub->sent.known = POSTING_BOOK_SENT_START | POSTING_BOOK_SENT_TITLE | POSTING_BOOK_SENT_TEXT;
    CHECK(test, posting_book_sent_place(pub) == NULL);
    posting_book_fill_sent(&pub->sent, &words);
    CHECK(test, posting_book_sent_place(pub) == &pub->sent.place);
    CHECK(test, posting_route_same_place(posting_book_sent_place(pub), &place));
}

static void t_book_a_send_by_a_worker_counts_while_it_is_held(ctest_t *test) {
    posting_book_pub *pub = &book_test_pubs[6];
    posting_book_send send = {.post_id = pub->post_id, .revision = 2, .with_answer = 1};
    book_test_fill();
    *pub = (posting_book_pub){.due_utc = 5, .revision = 1, .used = 1, .state = POSTING_BOOK_PUB_IN_FLIGHT, .mode = POSTING_BOOK_MODE_DESK};
    memcpy(pub->post_id, book_test_id_of(6), POSTING_BOOK_ID_BYTES);
    CHECK(test, posting_book_other_send(book_test_pubs, &send) == pub->pub_id);
    CHECK(test, !posting_book_is_unclear(pub, false));
    send.revision = 1;
    CHECK(test, posting_book_other_send(book_test_pubs, &send) == NULL);
    pub->mode = 1;
    CHECK(test, !posting_book_is_unclear(pub, true));
    pub->is_answered = 1;
    CHECK(test, posting_book_is_unclear(pub, true));
    pub->state = POSTING_BOOK_PUB_UNKNOWN;
    CHECK(test, posting_book_is_unclear(pub, false));
    pub->due_utc = 0;
    CHECK(test, !posting_book_is_unclear(pub, true));
}

static void t_book_the_newest_open_send_without_a_number(ctest_t *test) {
    posting_book_pub *pub = &book_test_pubs[6];
    posting_book_post *post = &book_test_posts[6];
    book_test_fill();
    memset(book_test_pubs, 0, sizeof book_test_pubs);
    post->state = POSTING_BOOK_POST_DRAFT;
    *pub = (posting_book_pub){.revision = 1, .used = 1, .state = POSTING_BOOK_PUB_LIVE, .mode = POSTING_BOOK_MODE_API};
    memcpy(pub->post_id, post->post_id, POSTING_BOOK_ID_BYTES);
    CHECK(test, posting_book_without_number(book_test_pubs, post) == pub->pub_id);
    for (uint8_t state = 0; state <= POSTING_BOOK_POST_WITHDRAWN; state++) {
        post->state = state;
        CHECK_EQ_U64(test, posting_book_without_number(book_test_pubs, post) != NULL, state == 1u || state == 2u);
    }
    post->state = POSTING_BOOK_POST_DRAFT;
    book_test_pubs[9] = *pub;
    book_test_pubs[9].revision = 2;
    book_test_pubs[9].remote_id_bytes = 2;
    CHECK(test, posting_book_online(book_test_pubs, post->post_id) == &book_test_pubs[9]);
    CHECK(test, posting_book_without_number(book_test_pubs, post) == NULL);
    book_test_pubs[9].is_closed = 1;
    CHECK(test, posting_book_without_number(book_test_pubs, post) == pub->pub_id);
    pub->mode = POSTING_BOOK_MODE_DESK;
    CHECK(test, posting_book_without_number(book_test_pubs, post) == NULL);
    pub->is_closed = 1;
    CHECK(test, posting_book_online(book_test_pubs, post->post_id) == NULL);
}

static void t_book_the_message_of_an_edit_is_the_newest_with_a_number(ctest_t *test) {
    posting_book_pub *edit = &book_test_pubs[6];
    book_test_fill();
    CHECK(test, posting_book_message_of(book_test_pubs, edit) == NULL);
    for (uint32_t slot = 7; slot < 11; slot++) {
        memcpy(book_test_pubs[slot].post_id, edit->post_id, POSTING_BOOK_ID_BYTES);
        book_test_pubs[slot].remote_id_bytes = 2;
        book_test_pubs[slot].order = slot;
    }
    book_test_pubs[9].channel = 3;
    book_test_pubs[10].used = 0;
    CHECK(test, posting_book_message_of(book_test_pubs, edit) == &book_test_pubs[8]);
    edit->remote_id_bytes = 2;
    CHECK(test, posting_book_message_of(book_test_pubs, edit) == edit);
}

CTEST_SUITE("posting_book",
            {"the_newest_open_send_without_a_number", t_book_the_newest_open_send_without_a_number},
            {"the_message_of_an_edit_is_the_newest_with_a_number", t_book_the_message_of_an_edit_is_the_newest_with_a_number},
            {"keeps_a_known_row_and_takes_a_free_one", t_book_keeps_a_known_row_and_takes_a_free_one},
            {"gives_the_oldest_ended_post_away_first", t_book_gives_the_oldest_ended_post_away_first},
            {"gives_the_oldest_failed_send_away_first", t_book_gives_the_oldest_failed_send_away_first},
            {"keeps_an_open_match_as_long_as_it_can", t_book_keeps_an_open_match_as_long_as_it_can},
            {"a_new_revision_keeps_what_is_online", t_book_a_new_revision_keeps_what_is_online},
            {"finds_a_post_only_with_its_revision", t_book_finds_a_post_only_with_its_revision},
            {"counts_what_is_used_and_final", t_book_counts_what_is_used_and_final},
            {"notes_which_revision_is_online", t_book_notes_which_revision_is_online},
            {"a_number_of_a_look_is_a_match", t_book_a_number_of_a_look_is_a_match},
            {"the_answer_to_a_change_is_no_match", t_book_the_answer_to_a_change_is_no_match},
            {"a_sent_number_is_no_match_and_a_refused_one_stays_closed",
             t_book_a_sent_number_is_no_match_and_a_refused_one_stays_closed},
            {"a_number_replaces_the_whole_old_one", t_book_a_number_replaces_the_whole_old_one},
            {"names_the_place_of_a_send_only_when_it_is_known", t_book_names_the_place_of_a_send_only_when_it_is_known},
            {"a_send_by_a_worker_counts_while_it_is_held", t_book_a_send_by_a_worker_counts_while_it_is_held})
