#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"

static pub_follow_state case_follow;
static publications_book case_pubs;

static void t_a_match_is_open_until_a_person_answers(ctest_t *test) {
    publications_record record = {.pub_id = {7}, .channel = 1, .state = EDITORIAL_PUB_LIVE_STATE, .is_number_found = 1};
    memset(&case_follow, 0, sizeof case_follow);
    CHECK(test, resolve_case_is_match(&case_follow, &record));
    record.is_number_found = 0;
    CHECK(test, !resolve_case_is_match(&case_follow, &record));
    record.is_number_found = 1;
    record.state = EDITORIAL_PUB_FAILED_STATE;
    CHECK(test, !resolve_case_is_match(&case_follow, &record));
}

static void t_only_an_approved_newer_text_waits(ctest_t *test) {
    publications_record record = {.revision = 1};
    posts_entry entry = {.revision = 1, .state = EDITORIAL_POST_APPROVED_STATE};
    CHECK(test, !resolve_case_new_text_waits(NULL, &record));
    CHECK(test, !resolve_case_new_text_waits(&entry, &record) && !resolve_case_is_behind(&entry, &record));
    entry.revision = 2;
    CHECK(test, resolve_case_new_text_waits(&entry, &record) && !resolve_case_is_behind(&entry, &record));
    entry.state = EDITORIAL_POST_SCHEDULED_STATE;
    CHECK(test, resolve_case_new_text_waits(&entry, &record));
    entry.state = EDITORIAL_POST_DRAFT;
    CHECK(test, !resolve_case_new_text_waits(&entry, &record) && resolve_case_is_behind(&entry, &record));
}

static void t_a_message_without_a_waiting_text_is_behind(ctest_t *test) {
    const publications_record record = {.revision = 1};
    const posts_entry entry = {.revision = 1, .state = EDITORIAL_POST_STALE_STATE};
    CHECK(test, resolve_case_is_behind(NULL, &record));
    CHECK(test, resolve_case_is_behind(&entry, &record));
}

static void t_the_next_step_follows_the_state(ctest_t *test) {
    posts_entry entry = {.state = EDITORIAL_POST_DRAFT};
    CHECK_EQ_U64(test, resolve_case_next_step(&entry), RESOLVE_WORDS_NEXT_APPROVE);
    entry.state = EDITORIAL_POST_STALE_STATE;
    CHECK_EQ_U64(test, resolve_case_next_step(&entry), RESOLVE_WORDS_NEXT_EDIT);
    entry.state = EDITORIAL_POST_WITHDRAWN_STATE;
    CHECK_EQ_U64(test, resolve_case_next_step(&entry), RESOLVE_WORDS_NEXT_NONE);
}

static void t_a_second_send_has_four_refusals(ctest_t *test) {
    resolve_words_case words = {.is_edit = 1, .is_withdrawn = 1, .is_newer = 1};
    CHECK_EQ_U64(test, resolve_case_no_second_send(&words, EDITORIAL_MODE_API), RESOLVE_WORDS_NO_EDIT_AGAIN);
    words.is_edit = 0;
    CHECK_EQ_U64(test, resolve_case_no_second_send(&words, EDITORIAL_MODE_API + 1), RESOLVE_WORDS_NO_DESK_AGAIN);
    CHECK_EQ_U64(test, resolve_case_no_second_send(&words, EDITORIAL_MODE_API), RESOLVE_WORDS_NO_WITHDRAWN);
    words.is_withdrawn = 0;
    CHECK_EQ_U64(test, resolve_case_no_second_send(&words, EDITORIAL_MODE_API), RESOLVE_WORDS_NO_NEWER);
    words.is_newer = 0;
    CHECK_EQ_U64(test, resolve_case_no_second_send(&words, EDITORIAL_MODE_API), RESOLVE_WORDS_NO_CLEAR);
}

static void t_an_empty_book_has_no_lost_answer(ctest_t *test) {
    static const uint8_t post_id[EDITORIAL_ID_BYTES] = {5};
    memset(&case_pubs, 0, sizeof case_pubs);
    CHECK(test, resolve_case_unclear(NULL, &case_pubs, post_id, false) == NULL && resolve_case_unclear(NULL, &case_pubs, post_id, true) == NULL);
}

CTEST_SUITE("resolve_case",
            {"a_match_is_open_until_a_person_answers", t_a_match_is_open_until_a_person_answers},
            {"only_an_approved_newer_text_waits", t_only_an_approved_newer_text_waits},
            {"a_message_without_a_waiting_text_is_behind", t_a_message_without_a_waiting_text_is_behind},
            {"the_next_step_follows_the_state", t_the_next_step_follows_the_state},
            {"a_second_send_has_four_refusals", t_a_second_send_has_four_refusals},
            {"an_empty_book_has_no_lost_answer", t_an_empty_book_has_no_lost_answer})
