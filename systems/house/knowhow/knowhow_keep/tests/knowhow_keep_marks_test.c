#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_kit.h"

enum { FIRST = 100, PERSON = 40, OTHER_PERSON = 41, DAY = 20800 };

static knowhow_keep_state state;

static void reset(uint32_t articles) {
    memset(&state, 0, sizeof state);
    knowhow_kit_at(knowhow_kit_time_us);
    for (uint32_t index = 0; index < articles; index++) {
        knowhow_kit_article made = {.article = FIRST + index, .version = 1, .editor = KIT_EDITOR, .access = KNOWHOW_ACCESS_STAFF,
                                    .texts = {"Till", "Count it.", "", ""}};
        knowhow_kit_set(&state, &made);
    }
}

static const knowhow_keep_article *article_of(uint32_t article) {
    return knowhow_keep_find(&state.book, article);
}

static void t_sixteen_links_fit_and_the_seventeenth_is_not_applied(ctest_t *test) {
    reset(18);
    for (uint32_t index = 1; index <= KNOWHOW_KEEP_LINKS; index++) knowhow_kit_link(&state, FIRST, FIRST + index, 1);
    CHECK_EQ_U64(test, knowhow_keep_links(article_of(FIRST)), 16);
    CHECK_EQ_U64(test, state.book.unapplied, 0);
    knowhow_kit_link(&state, FIRST, FIRST + 17u, 1);
    CHECK_EQ_U64(test, knowhow_keep_links(article_of(FIRST)), 16);
    CHECK(test, !knowhow_keep_linked(article_of(FIRST), FIRST + 17u));
    CHECK_EQ_U64(test, state.book.unapplied, 1);
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_an_unlink_keeps_the_order_of_the_other_links(ctest_t *test) {
    reset(4);
    knowhow_kit_link(&state, FIRST, FIRST + 1u, 1);
    knowhow_kit_link(&state, FIRST, FIRST + 2u, 1);
    knowhow_kit_link(&state, FIRST, FIRST + 3u, 1);
    knowhow_kit_link(&state, FIRST, FIRST + 1u, 0);
    CHECK_EQ_U64(test, knowhow_keep_links(article_of(FIRST)), 2);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.links[0], FIRST + 2u);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.links[1], FIRST + 3u);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.links[2], 0);
    CHECK(test, !knowhow_keep_linked(article_of(FIRST + 1u), FIRST));
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_a_link_that_changes_nothing_or_names_no_article_is_not_applied(ctest_t *test) {
    knowhow_linked odd = {.article = FIRST, .target = FIRST + 1u, .editor = KIT_EDITOR, .linked = 1, .reserved = {0, 1, 0}};
    reset(2);
    knowhow_kit_link(&state, FIRST, FIRST + 1u, 1);
    knowhow_kit_link(&state, FIRST, FIRST + 1u, 1);
    knowhow_kit_link(&state, FIRST + 1u, FIRST, 0);
    knowhow_kit_link(&state, FIRST, FIRST, 1);
    knowhow_kit_link(&state, FIRST, 999, 1);
    knowhow_kit_link(&state, 999, FIRST, 1);
    knowhow_kit_link(&state, FIRST + 1u, FIRST, 2);
    knowhow_kit_fold(&state, KNOWHOW_LINKED, &odd, sizeof odd);
    CHECK_EQ_U64(test, state.book.unapplied, 7);
    CHECK_EQ_U64(test, knowhow_keep_links(article_of(FIRST)), 1);
    CHECK_EQ_U64(test, knowhow_keep_links(article_of(FIRST + 1u)), 0);
}

static void t_a_check_keeps_its_day_version_and_checker(ctest_t *test) {
    knowhow_kit_article second = {.article = FIRST, .version = 2, .editor = KIT_EDITOR, .access = KNOWHOW_ACCESS_STAFF,
                                  .texts = {"Till", "Count it twice.", "", ""}};
    reset(1);
    knowhow_kit_set(&state, &second);
    knowhow_kit_checked(&state, FIRST, 2, DAY);
    CHECK_EQ_I64(test, article_of(FIRST)->marks.checked_day, DAY);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.checked_version, 2);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.checker, KIT_EDITOR);
    knowhow_kit_checked(&state, FIRST, 3, DAY + 1);
    knowhow_kit_checked(&state, FIRST, 0, DAY + 1);
    knowhow_kit_checked(&state, FIRST, 1, KNOWHOW_DAY_MIN - 1);
    knowhow_kit_checked(&state, FIRST, 1, KNOWHOW_DAY_MAX + 1);
    knowhow_kit_checked(&state, 999, 1, DAY + 1);
    CHECK_EQ_U64(test, state.book.unapplied, 5);
    knowhow_kit_checked(&state, FIRST, 1, KNOWHOW_DAY_MAX);
    CHECK_EQ_I64(test, article_of(FIRST)->marks.checked_day, KNOWHOW_DAY_MAX);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.checked_version, 1);
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_an_archive_and_its_undoing_apply_once_each(ctest_t *test) {
    knowhow_archived odd = {.article = FIRST, .editor = KIT_EDITOR, .archived = 1, .reserved = {0, 0, 7}};
    reset(1);
    knowhow_kit_fold(&state, KNOWHOW_ARCHIVED, &odd, sizeof odd);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.archived, 0);
    knowhow_kit_archived(&state, FIRST, 1);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.archived, 1);
    knowhow_kit_archived(&state, FIRST, 1);
    knowhow_kit_archived(&state, FIRST, 2);
    knowhow_kit_archived(&state, 999, 1);
    knowhow_kit_archived(&state, FIRST, 0);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.archived, 0);
    CHECK_EQ_U64(test, state.book.unapplied, 4);
}

static void t_required_reading_takes_positions_and_the_two_roles(ctest_t *test) {
    reset(1);
    CHECK(test, !knowhow_keep_required(article_of(FIRST)));
    knowhow_kit_required(&state, FIRST, 0x80000001u, KNOWHOW_ROLES_ALL);
    CHECK(test, knowhow_keep_required(article_of(FIRST)));
    CHECK_EQ_U64(test, article_of(FIRST)->marks.positions, 0x80000001u);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.roles, KNOWHOW_ROLES_ALL);
    knowhow_kit_required(&state, FIRST, 0x80000001u, KNOWHOW_ROLES_ALL);
    knowhow_kit_required(&state, FIRST, 1, KNOWHOW_ROLES_ALL + 1u);
    CHECK_EQ_U64(test, state.book.unapplied, 2);
    knowhow_kit_required(&state, FIRST, 0, 0);
    CHECK(test, !knowhow_keep_required(article_of(FIRST)));
}

static void t_required_reading_takes_everyone_or_named_people_without_roles(ctest_t *test) {
    static const knowhow_readers_set everyone = {.article = FIRST, .editor = KIT_EDITOR, .everyone = 1};
    static const knowhow_readers_set named = {.article = FIRST, .editor = KIT_EDITOR, .count = 2, .people = {PERSON, OTHER_PERSON}};
    static const knowhow_readers_set twice = {.article = FIRST, .editor = KIT_EDITOR, .count = 2, .people = {PERSON, PERSON}};
    static const knowhow_readers_set wrong = {.article = FIRST, .editor = KIT_EDITOR, .everyone = 2};
    static const knowhow_readers_set many = {.article = FIRST, .editor = KIT_EDITOR, .count = KNOWHOW_READERS_PEOPLE + 1};
    static const knowhow_readers_set none = {.article = FIRST, .editor = KIT_EDITOR};
    reset(1);
    knowhow_kit_readers(&state, &everyone);
    CHECK(test, knowhow_keep_required(article_of(FIRST)));
    CHECK_EQ_U64(test, article_of(FIRST)->marks.roles, 0);
    knowhow_kit_readers(&state, &named);
    CHECK(test, knowhow_keep_named(article_of(FIRST), OTHER_PERSON));
    CHECK(test, !knowhow_keep_named(article_of(FIRST), 0));
    CHECK_EQ_U64(test, article_of(FIRST)->marks.everyone, 0);
    knowhow_kit_readers(&state, &named);
    knowhow_kit_readers(&state, &twice);
    knowhow_kit_readers(&state, &wrong);
    knowhow_kit_readers(&state, &many);
    CHECK_EQ_U64(test, state.book.unapplied, 4);
    knowhow_kit_readers(&state, &none);
    CHECK(test, !knowhow_keep_required(article_of(FIRST)));
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_a_new_version_keeps_the_marks(ctest_t *test) {
    knowhow_kit_article second = {.article = FIRST, .version = 2, .editor = KIT_EDITOR, .access = KNOWHOW_ACCESS_STAFF,
                                  .texts = {"Till", "Twice.", "", ""}};
    reset(2);
    knowhow_kit_link(&state, FIRST, FIRST + 1u, 1);
    knowhow_kit_archived(&state, FIRST, 1);
    knowhow_kit_required(&state, FIRST, 4, KNOWHOW_ROLE_DOOR);
    knowhow_kit_checked(&state, FIRST, 1, DAY);
    knowhow_kit_set(&state, &second);
    CHECK(test, knowhow_keep_linked(article_of(FIRST), FIRST + 1u));
    CHECK_EQ_U64(test, article_of(FIRST)->marks.archived, 1);
    CHECK_EQ_U64(test, article_of(FIRST)->marks.roles, KNOWHOW_ROLE_DOOR);
    CHECK_EQ_I64(test, article_of(FIRST)->marks.checked_day, DAY);
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_a_read_of_a_newer_version_starts_the_receipt_again(ctest_t *test) {
    reset(0);
    knowhow_kit_read(&state, FIRST, 1, PERSON);
    knowhow_kit_read(&state, FIRST, 1, OTHER_PERSON);
    CHECK(test, knowhow_keep_has_read(&state.receipts, FIRST, 1, PERSON));
    CHECK(test, knowhow_keep_has_read(&state.receipts, FIRST, 1, OTHER_PERSON));
    knowhow_kit_read(&state, FIRST, 1, PERSON);
    CHECK_EQ_U64(test, state.receipts.unapplied, 1);
    knowhow_kit_read(&state, FIRST, 2, OTHER_PERSON);
    CHECK(test, knowhow_keep_has_read(&state.receipts, FIRST, 2, OTHER_PERSON));
    CHECK(test, !knowhow_keep_has_read(&state.receipts, FIRST, 2, PERSON));
    CHECK(test, !knowhow_keep_has_read(&state.receipts, FIRST, 1, PERSON));
    knowhow_kit_read(&state, FIRST, 1, PERSON);
    knowhow_kit_read(&state, 0, 1, PERSON);
    knowhow_kit_read(&state, FIRST, 0, PERSON);
    knowhow_kit_read(&state, FIRST, 2, 0);
    CHECK_EQ_U64(test, state.receipts.unapplied, 5);
    CHECK_EQ_U64(test, state.receipts.count, 1);
    CHECK_EQ_U64(test, state.receipts.reader_count, 2);
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_sixty_four_readers_fit_and_the_sixty_fifth_is_not_applied(ctest_t *test) {
    reset(0);
    for (uint32_t person = 1; person <= KNOWHOW_KEEP_READERS; person++) knowhow_kit_read(&state, FIRST, 1, person * 3u);
    CHECK_EQ_U64(test, state.receipts.reader_count, 64);
    CHECK_EQ_U64(test, state.receipts.receipts[0].readers, UINT64_MAX);
    CHECK(test, !knowhow_keep_reader_room(&state.receipts, 1000));
    CHECK(test, knowhow_keep_reader_room(&state.receipts, 3));
    knowhow_kit_read(&state, FIRST, 1, 1000);
    CHECK_EQ_U64(test, state.receipts.unapplied, 1);
    CHECK(test, !knowhow_keep_has_read(&state.receipts, FIRST, 1, 1000));
    knowhow_kit_read(&state, FIRST + 1u, 1, KNOWHOW_KEEP_READERS * 3u);
    CHECK(test, knowhow_keep_has_read(&state.receipts, FIRST + 1u, 1, KNOWHOW_KEEP_READERS * 3u));
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_receipts_hold_512_articles_and_one_more_is_not_applied(ctest_t *test) {
    reset(0);
    for (uint32_t index = 0; index < KNOWHOW_KEEP_ARTICLES; index++) knowhow_kit_read(&state, FIRST + index, 1, PERSON);
    CHECK_EQ_U64(test, state.receipts.count, 512);
    knowhow_kit_read(&state, FIRST + KNOWHOW_KEEP_ARTICLES, 1, PERSON);
    CHECK_EQ_U64(test, state.receipts.count, 512);
    CHECK_EQ_U64(test, state.receipts.unapplied, 1);
    CHECK(test, knowhow_keep_receipt(&state.receipts, FIRST + KNOWHOW_KEEP_ARTICLES) == NULL);
    CHECK(test, knowhow_kit_sound(&state));
}

CTEST_SUITE("knowhow_keep_marks",
            {"sixteen_links_fit_and_the_seventeenth_is_not_applied", t_sixteen_links_fit_and_the_seventeenth_is_not_applied},
            {"an_unlink_keeps_the_order_of_the_other_links", t_an_unlink_keeps_the_order_of_the_other_links},
            {"a_link_that_changes_nothing_or_names_no_article_is_not_applied",
             t_a_link_that_changes_nothing_or_names_no_article_is_not_applied},
            {"a_check_keeps_its_day_version_and_checker", t_a_check_keeps_its_day_version_and_checker},
            {"an_archive_and_its_undoing_apply_once_each", t_an_archive_and_its_undoing_apply_once_each},
            {"required_reading_takes_positions_and_the_two_roles", t_required_reading_takes_positions_and_the_two_roles},
            {"required_reading_takes_everyone_or_named_people_without_roles",
             t_required_reading_takes_everyone_or_named_people_without_roles},
            {"a_new_version_keeps_the_marks", t_a_new_version_keeps_the_marks},
            {"a_read_of_a_newer_version_starts_the_receipt_again", t_a_read_of_a_newer_version_starts_the_receipt_again},
            {"sixty_four_readers_fit_and_the_sixty_fifth_is_not_applied",
             t_sixty_four_readers_fit_and_the_sixty_fifth_is_not_applied},
            {"receipts_hold_512_articles_and_one_more_is_not_applied", t_receipts_hold_512_articles_and_one_more_is_not_applied})
