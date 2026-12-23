#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_match_kit.h"
#include "systems/posting/foreign/posting_foreign.h"

static const char POSTS_PICTURE_A[] = "https://media.example.test/a.jpg";
static const char POSTS_PICTURE_B[] = "https://media.example.test/b.jpg";

static pictures_kit_list posts_picture_list;
static uint8_t posts_picture_hash[EDITORIAL_HASH_BYTES];

static void posts_picture_note_hash(uint32_t number) {
    memcpy(posts_picture_hash, posts_match_entry(number)->content_hash, sizeof posts_picture_hash);
}

static bool posts_picture_hash_held(uint32_t number) {
    return memcmp(posts_picture_hash, posts_match_entry(number)->content_hash, sizeof posts_picture_hash) == 0;
}

static posting_pictures_why posts_picture_ask_list(void) {
    editorial_post_images_set head;
    ev_bytes tail = {.bytes = posts_picture_list.bytes + sizeof head, .len = posts_picture_list.len - (uint32_t)sizeof head};
    posting_pictures_why found;
    memcpy(&head, posts_picture_list.bytes, sizeof head);
    found = posting_content_pictures_check(&posts_match_content, &head, tail);
    if (found == POSTING_PICTURES_OUTSIDE_BASE) return found;
    return posts_pictures_check(&test_state, &head, tail) == found ? found : POSTING_PICTURES_OUTSIDE_BASE;
}

static bool posts_picture_kept(uint32_t event_number) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    pictures_kit_id(event_id, event_number, false);
    return posting_pictures_of(&test_state.pictures, event_id).count > 0 &&
           posting_pictures_of(&posts_match_content.pictures, event_id).count > 0;
}

static bool posts_picture_taken(uint32_t event_number, const char *address) {
    posts_match_refused refused = posts_match_picture(event_number, address);
    return refused.posts == 0 && refused.content == 0;
}

static bool posts_picture_refused(uint32_t event_number, const char *address) {
    posts_match_refused refused = posts_match_picture(event_number, address);
    return refused.posts == 1 && refused.content == 1;
}

static void posts_picture_run_case(ctest_t *test, const pictures_kit_case *item, bool has_event) {
    uint16_t kind = has_event ? POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET : EDITORIAL_POST_IMAGES_SET;
    bool takes = has_event ? item->event_ok : item->post_why == POSTING_PICTURES_OK;
    posts_match_refused refused;
    posts_match_reset();
    CHECK(test, posts_match_post(1, 1, 1, has_event));
    posts_picture_note_hash(1);
    pictures_kit_case_list(item, has_event, &posts_picture_list);
    refused = posts_match_list(kind, &posts_picture_list);
    CHECK_EQ_U64(test, refused.posts, takes ? 0 : 1);
    CHECK_EQ_U64(test, refused.content, takes ? 0 : 1);
    CHECK(test, posts_match_same_hash(1));
    CHECK_EQ_U64(test, posts_picture_hash_held(1), !takes || item->count == 0);
}

static void t_posts_pictures_both_modules_answer_every_case_alike(ctest_t *test) {
    for (size_t index = 0; index < PICTURES_KIT_CASES; index++) {
        posts_picture_run_case(test, &PICTURES_KIT_TABLE[index], false);
        posts_picture_run_case(test, &PICTURES_KIT_TABLE[index], true);
    }
}

static void t_posts_pictures_set_replaced_and_removed_change_the_hash(ctest_t *test) {
    static const char *const steps[] = {POSTS_PICTURE_A, POSTS_PICTURE_A, POSTS_PICTURE_B, NULL};
    static const bool changes[] = {true, false, true, true};
    uint8_t without[EDITORIAL_HASH_BYTES];
    posts_match_reset();
    CHECK(test, posts_match_post(1, 1, 1, false));
    memcpy(without, posts_match_entry(1)->content_hash, sizeof without);
    for (size_t step = 0; step < 4; step++) {
        posts_picture_note_hash(1);
        CHECK(test, posts_picture_taken(1, steps[step]));
        CHECK(test, posts_match_same_hash(1));
        CHECK_EQ_U64(test, posts_picture_hash_held(1), !changes[step]);
    }
    CHECK_EQ_MEM(test, posts_match_entry(1)->content_hash, 32, without, 32);
}

static void t_posts_pictures_known_before_the_draft_are_in_its_hash(ctest_t *test) {
    posts_match_reset();
    CHECK(test, posts_match_post(1, 1, 1, false));
    CHECK(test, posts_picture_taken(1, POSTS_PICTURE_A));
    posts_picture_note_hash(1);
    posts_match_reset();
    CHECK(test, posts_picture_taken(1, POSTS_PICTURE_A));
    CHECK(test, posts_match_post(1, 1, 1, false));
    CHECK(test, posts_match_same_hash(1) && posts_picture_hash_held(1));
}

static void t_posts_pictures_of_the_calendar_never_reach_a_composed_post(ctest_t *test) {
    posts_match_reset();
    CHECK(test, posts_match_post(1, 1, 1, false));
    posts_picture_note_hash(1);
    pictures_kit_one(&posts_picture_list, 1, POSTS_PICTURE_A);
    (void)posts_match_list(POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, &posts_picture_list);
    CHECK(test, posts_match_same_hash(1) && posts_picture_hash_held(1));
}

static void posts_picture_fill(ctest_t *test, uint32_t waiting) {
    posts_match_reset();
    CHECK(test, posts_match_post(1, 1, 1, false));
    CHECK(test, posts_picture_taken(1, POSTS_PICTURE_A));
    if (waiting != EDITORIAL_POST_DRAFT) CHECK(test, posts_match_move(1, EDITORIAL_POST_APPROVED_STATE));
    for (uint32_t number = 2; number <= 128; number++) CHECK(test, posts_picture_taken(number, POSTS_PICTURE_A));
}

static void t_posts_pictures_full_table_keeps_the_waiting_post(ctest_t *test) {
    posts_picture_fill(test, EDITORIAL_POST_DRAFT);
    posts_picture_note_hash(1);
    for (uint32_t number = 129; number <= 400; number++) CHECK(test, posts_picture_taken(number, POSTS_PICTURE_B));
    CHECK(test, posts_picture_kept(1) && posts_picture_kept(400) && !posts_picture_kept(2));
    CHECK(test, posts_match_same_hash(1) && posts_picture_hash_held(1));
}

static void posts_picture_all_waiting(ctest_t *test) {
    posts_match_reset();
    for (uint32_t number = 1; number <= 128; number++) {
        CHECK(test, posts_match_post(number, 1, number, false));
        CHECK(test, posts_picture_taken(number, POSTS_PICTURE_A));
    }
}

static void t_posts_pictures_table_of_waiting_posts_refuses_the_next(ctest_t *test) {
    posts_picture_all_waiting(test);
    CHECK(test, posts_picture_refused(129, POSTS_PICTURE_A));
    CHECK(test, posts_picture_taken(64, POSTS_PICTURE_B));
    for (uint32_t number = 1; number <= 128; number++) {
        CHECK(test, posts_picture_kept(number));
        CHECK(test, posts_match_same_hash(number));
    }
}

static void t_posts_pictures_a_closed_post_makes_room(ctest_t *test) {
    posts_picture_all_waiting(test);
    CHECK(test, posts_match_move(90, EDITORIAL_POST_WITHDRAWN_STATE));
    CHECK(test, posts_picture_taken(129, POSTS_PICTURE_A));
    CHECK(test, posts_picture_kept(129));
    CHECK(test, posts_picture_kept(1));
    CHECK(test, !posts_picture_kept(90));
}

static void t_posts_pictures_which_states_hold_the_row(ctest_t *test) {
    static const uint8_t targets[] = {EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_POST_STALE_STATE,
                                      EDITORIAL_POST_REJECTED_STATE, EDITORIAL_POST_WITHDRAWN_STATE, 0};
    static const bool held[] = {true, true, true, false, false, false};
    for (size_t index = 0; index < sizeof targets; index++) {
        posts_picture_fill(test, targets[index] == EDITORIAL_POST_REJECTED_STATE ? EDITORIAL_POST_DRAFT : EDITORIAL_POST_APPROVED_STATE);
        if (targets[index] == 0) CHECK(test, posts_match_move(1, EDITORIAL_POST_SCHEDULED_STATE));
        if (targets[index] != EDITORIAL_POST_APPROVED_STATE) CHECK(test, posts_match_move(1, targets[index]));
        CHECK(test, posts_picture_taken(129, POSTS_PICTURE_A));
        CHECK_EQ_U64(test, posts_picture_kept(1), held[index]);
        CHECK_EQ_U64(test, posts_picture_kept(2), !held[index]);
    }
}

static void t_posts_pictures_new_revision_of_a_live_post_holds_again(ctest_t *test) {
    posts_picture_fill(test, EDITORIAL_POST_APPROVED_STATE);
    CHECK(test, posts_match_move(1, EDITORIAL_POST_SCHEDULED_STATE));
    CHECK(test, posts_match_move(1, 0));
    CHECK_EQ_U64(test, posts_match_entry(1)->is_live, 1);
    CHECK(test, posts_match_move(1, EDITORIAL_POST_STALE_STATE));
    CHECK(test, posts_match_post(1, 2, 1, false));
    CHECK_EQ_U64(test, posts_match_entry(1)->is_live, 0);
    CHECK(test, posts_picture_taken(129, POSTS_PICTURE_A));
    CHECK(test, posts_picture_kept(1) && !posts_picture_kept(2));
}

static void posts_picture_base(ctest_t *test) {
    editorial_image_base_set base = {.base_bytes = 27};
    unsigned char room[sizeof base + 27];
    memcpy(room, &base, sizeof base);
    memcpy(room + sizeof base, POSTS_PICTURE_A, 27);
    CHECK_EQ_U64(test, posts_match_fold(EDITORIAL_IMAGE_BASE_SET, room, sizeof room).content, 0);
}

static posting_pictures_why posts_picture_ask(uint32_t number, const char *address) {
    pictures_kit_one(&posts_picture_list, number, address);
    return posts_picture_ask_list();
}

static void t_posts_pictures_check_names_the_reason(ctest_t *test) {
    posts_match_reset();
    CHECK_EQ_U64(test, posts_picture_ask(1, POSTS_PICTURE_A), POSTING_PICTURES_OUTSIDE_BASE);
    posts_picture_base(test);
    CHECK_EQ_U64(test, posts_picture_ask(1, POSTS_PICTURE_A), POSTING_PICTURES_OK);
    CHECK_EQ_U64(test, posts_picture_ask(1, "https://other.example.test/a.jpg"), POSTING_PICTURES_OUTSIDE_BASE);
    CHECK_EQ_U64(test, posts_picture_ask(1, "http://media.example.test/a.jpg"), POSTING_PICTURES_BAD_ADDRESS);
    pictures_kit_case_list(&PICTURES_KIT_TABLE[3], false, &posts_picture_list);
    CHECK_EQ_U64(test, posts_picture_ask_list(), POSTING_PICTURES_TOO_MANY);
    posts_picture_all_waiting(test);
    posts_picture_base(test);
    CHECK_EQ_U64(test, posts_picture_ask(129, POSTS_PICTURE_A), POSTING_PICTURES_FULL);
    CHECK_EQ_U64(test, posts_picture_ask(128, POSTS_PICTURE_A), POSTING_PICTURES_OK);
}

static bool posts_picture_counts(uint32_t number, uint8_t named, uint8_t ready) {
    posting_content_pictures found;
    if (!posting_content_picture_count(&posts_match_content, posts_match_entry(number)->post_id, &found)) return false;
    return found.named == named && found.ready == ready;
}

static void t_posts_pictures_count_of_a_post(ctest_t *test) {
    static const uint8_t unknown[EDITORIAL_ID_BYTES] = {1};
    posting_content_pictures found;
    posts_match_reset();
    CHECK(test, posts_match_post(1, 1, 1, false));
    CHECK(test, posts_picture_counts(1, 1, 0));
    CHECK(test, posts_picture_taken(1, POSTS_PICTURE_A));
    CHECK(test, posts_picture_counts(1, 1, 0));
    posts_picture_base(test);
    CHECK(test, posts_picture_counts(1, 1, 1));
    CHECK(test, posts_picture_taken(1, "https://other.example.test/a.jpg"));
    CHECK(test, posts_picture_counts(1, 1, 0));
    CHECK(test, !posting_content_picture_count(&posts_match_content, unknown, &found));
}

static void posts_picture_prefix(ctest_t *test, const char *text) {
    editorial_image_form_set form = {.prefix_bytes = 8, .channel = 1};
    unsigned char room[sizeof form + 8];
    memcpy(room, &form, sizeof form);
    memcpy(room + sizeof form, text, 8);
    CHECK_EQ_U64(test, posts_match_fold(EDITORIAL_IMAGE_FORM_SET, room, sizeof room).content, 0);
}

static void t_posts_pictures_a_prefix_is_not_in_the_hash(ctest_t *test) {
    for (uint32_t kind = 0; kind < 2; kind++) {
        uint8_t event_id[EDITORIAL_ID_BYTES];
        bool has_event = kind == 1;
        posts_match_reset();
        CHECK(test, posts_match_post(1, 1, 1, has_event));
        pictures_kit_id(event_id, 1, has_event);
        pictures_kit_start(&posts_picture_list, event_id);
        pictures_kit_add(&posts_picture_list, "square", "https://media.example.test/a.webp");
        (void)posts_match_list(has_event ? POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET : EDITORIAL_POST_IMAGES_SET, &posts_picture_list);
        posts_picture_note_hash(1);
        posts_picture_prefix(test, "as=jpeg/");
        CHECK(test, posts_match_same_hash(1) && posts_picture_hash_held(1));
        posts_picture_prefix(test, "as=wide/");
        CHECK(test, posts_match_same_hash(1) && posts_picture_hash_held(1));
    }
}

int main(int argc, char **argv) {
    static const ctest_case_t cases[] = {
        {"both_modules_answer_every_case_alike", t_posts_pictures_both_modules_answer_every_case_alike},
        {"set_replaced_and_removed_change_the_hash", t_posts_pictures_set_replaced_and_removed_change_the_hash},
        {"known_before_the_draft_are_in_its_hash", t_posts_pictures_known_before_the_draft_are_in_its_hash},
        {"of_the_calendar_never_reach_a_composed_post", t_posts_pictures_of_the_calendar_never_reach_a_composed_post},
        {"full_table_keeps_the_waiting_post", t_posts_pictures_full_table_keeps_the_waiting_post},
        {"table_of_waiting_posts_refuses_the_next", t_posts_pictures_table_of_waiting_posts_refuses_the_next},
        {"a_closed_post_makes_room", t_posts_pictures_a_closed_post_makes_room},
        {"which_states_hold_the_row", t_posts_pictures_which_states_hold_the_row},
        {"new_revision_of_a_live_post_holds_again", t_posts_pictures_new_revision_of_a_live_post_holds_again},
        {"count_of_a_post", t_posts_pictures_count_of_a_post},
        {"check_names_the_reason", t_posts_pictures_check_names_the_reason},
        {"a_prefix_is_not_in_the_hash", t_posts_pictures_a_prefix_is_not_in_the_hash},
    };
    return ctest_run(argc, argv, "posts_pictures", cases, sizeof cases / sizeof cases[0]);
}
