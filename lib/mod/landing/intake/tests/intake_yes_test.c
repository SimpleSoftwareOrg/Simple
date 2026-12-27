#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/intake/tests/intake_kit.h"

enum { WORD = 5, OTHER_WORD = 6, PERSON = 31, OTHER_PERSON = 32 };

static uint32_t offered(ctest_t *test) {
    CHECK(test, intake_kit_open());
    landing_answered pushed = intake_kit_push(WORD, WORD);
    CHECK_EQ_U64(test, pushed.result, LANDING_RESULT_TAKEN);
    CHECK(test, intake_kit_fits(pushed.change));
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_JOINED), 0);
    return pushed.change;
}

static uint32_t seat_of(uint32_t change) {
    const intake_change *row = intake_find(intake_kit_book(), change);
    return row == NULL ? 0 : row->seat;
}

static uint8_t says(const landing_agreed *event) {
    return intake_kit_agree(event).why;
}

static void t_without_a_yes(ctest_t *test) {
    uint32_t change = offered(test);
    CHECK_EQ_U64(test, intake_kit_tick(3600), EVTEST_OK);
    CHECK_EQ_U64(test, seat_of(change), 0);
    CHECK(test, intake_kit_quiet());
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    landing_joined joined;
    CHECK(test, intake_kit_out(INTAKE_BIND_JOINED, 0, &joined, sizeof joined));
    CHECK(test, joined.seat == 1 && joined.change == change && joined.version == 1 && joined.project == 1 && joined.alone == 0);
    CHECK(test, intake_kit_folds_again());
}

static void t_another_commit(ctest_t *test) {
    uint32_t change = offered(test);
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_READER);
    intake_kit_id(event.commit, OTHER_WORD);
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OTHER_COMMIT);
    event = intake_kit_yes_of(change, INTAKE_KIT_READER);
    event.id_bytes = 32;
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OTHER_COMMIT);
    event = intake_kit_yes_of(change, INTAKE_KIT_READER);
    event.commit[19] ^= 1;
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OTHER_COMMIT);
    CHECK_EQ_U64(test, seat_of(change), 0);
}

static void t_the_old_version(ctest_t *test) {
    uint32_t change = offered(test);
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_READER);
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_NOT);
    CHECK_EQ_U64(test, seat_of(change), 1);
    CHECK_EQ_U64(test, intake_kit_push(WORD, OTHER_WORD).version, 2);
    CHECK(test, intake_kit_fits(change));
    CHECK_EQ_U64(test, seat_of(change), 0);
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OLD_VERSION);
    event.version = 3;
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_NO_CHANGE);
    event.version = 2;
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OTHER_COMMIT);
    CHECK_EQ_U64(test, seat_of(change), 0);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, seat_of(change), 2);
}

static void t_another_change(ctest_t *test) {
    uint32_t change = offered(test);
    landing_answered other = intake_kit_push(OTHER_WORD, WORD);
    CHECK(test, other.change != change && intake_kit_fits(other.change));
    CHECK_EQ_U64(test, intake_kit_yes(other.change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, seat_of(change), 0);
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_READER);
    event.change = other.change + 1;
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_NO_CHANGE);
}

static void t_the_author(ctest_t *test) {
    uint32_t change = offered(test);
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_AUTHOR + WORD);
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OWN_CHANGE);
    landing_brought brought = intake_kit_offer(OTHER_WORD, OTHER_WORD);
    brought.run = (landing_key){0};
    brought.person = PERSON;
    uint32_t other = intake_kit_bring(&brought).change;
    CHECK(test, intake_kit_fits(other));
    event = intake_kit_yes_of(other, INTAKE_KIT_READER);
    event.person = PERSON;
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OWN_CHANGE);
    event.person = OTHER_PERSON;
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_NOT);
    CHECK(test, seat_of(other) == 1 && seat_of(change) == 0);
}

static void t_the_first_author(ctest_t *test) {
    uint32_t change = offered(test);
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_AUTHOR + WORD);
    for (uint32_t version = 2; version <= 3; version++) {
        CHECK_EQ_U64(test, intake_kit_wish(change, LANDING_WISH_OUT).result, LANDING_RESULT_TAKEN);
        CHECK_EQ_U64(test, intake_kit_push_as(WORD, WORD, INTAKE_KIT_OTHER_READER + version).version, version);
        CHECK(test, intake_kit_fits(change));
        event.version = version;
        CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OWN_CHANGE);
        CHECK_EQ_U64(test, seat_of(change), 0);
    }
    CHECK(test, intake_kit_folds_again());
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, seat_of(change), 1);
}

static void t_the_author_of_an_older_version(ctest_t *test) {
    uint32_t change = offered(test);
    CHECK_EQ_U64(test, intake_kit_push_as(WORD, OTHER_WORD, INTAKE_KIT_OTHER_READER).version, 2);
    CHECK_EQ_U64(test, intake_kit_push_as(WORD, WORD, INTAKE_KIT_OTHER_READER).version, 3);
    CHECK(test, intake_kit_fits(change));
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_AUTHOR + WORD);
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OWN_CHANGE);
    CHECK_EQ_U64(test, seat_of(change), 0);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK(test, seat_of(change) == 1 && intake_kit_folds_again());
    CHECK_EQ_U64(test, intake_kit_wish(change, LANDING_WISH_OUT).result, LANDING_RESULT_TAKEN);
    event.version = 1;
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OLD_VERSION);
}

static void t_the_author_under_another_word(ctest_t *test) {
    uint32_t change = offered(test);
    uint32_t other = intake_kit_push(OTHER_WORD, WORD).change;
    CHECK(test, other != change && intake_kit_fits(other));
    landing_agreed event = intake_kit_yes_of(other, INTAKE_KIT_AUTHOR + WORD);
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OWN_CHANGE);
    CHECK_EQ_U64(test, intake_kit_wish(change, LANDING_WISH_OUT).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OWN_CHANGE);
    CHECK_EQ_U64(test, seat_of(other), 0);
    event = intake_kit_yes_of(other, INTAKE_KIT_READER);
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_NOT);
    CHECK_EQ_U64(test, seat_of(other), 1);
}

static void t_an_owner_who_wrote_it_under_another_word(ctest_t *test) {
    CHECK(test, intake_kit_open());
    landing_brought brought = intake_kit_offer(WORD, WORD);
    brought.person = PERSON;
    CHECK_EQ_U64(test, intake_kit_bring(&brought).result, LANDING_RESULT_TAKEN);
    uint32_t other = intake_kit_push(OTHER_WORD, WORD).change;
    CHECK_EQ_U64(test, intake_kit_owner_yes(other, PERSON).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_find(intake_kit_book(), other)->yes.owner, INTAKE_AUTHOR_OWNS);
    CHECK_EQ_U64(test, intake_kit_owner_yes(other, OTHER_PERSON).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_find(intake_kit_book(), other)->yes.owner, INTAKE_OTHER_OWNER);
}

static void t_a_wish_is_no_yes(ctest_t *test) {
    uint32_t change = offered(test);
    for (uint8_t what = LANDING_WISH_STOP; what <= LANDING_WISH_OPEN; what++) {
        landing_wished wish = {.answer_to = 80, .person = PERSON, .change = change, .version = 1, .what = what};
        CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_WISHED, &wish, sizeof wish), EVTEST_OK);
        landing_answered answer = {.about = intake_kit_book()->heard.seq, .answer_to = 80, .change = change, .version = 1, .result = LANDING_RESULT_TAKEN};
        CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_ANSWERED, &answer, sizeof answer), EVTEST_OK);
        CHECK_EQ_U64(test, intake_find(intake_kit_book(), change)->yes.reader_count, 0);
    }
    CHECK(test, intake_kit_tick(10) == EVTEST_OK && seat_of(change) == 0);
}

static void t_a_kind_of_tomorrow_is_no_yes(ctest_t *test) {
    uint32_t change = offered(test);
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_READER);
    event.kind = LANDING_AGREES_READ_AFTER;
    event.takes_back = 1;
    CHECK_EQ_U64(test, intake_kit_fold(INTAKE_BIND_AGREED, &event, sizeof event), EVTEST_OK);
    landing_answered answer = {.about = intake_kit_book()->heard.seq, .change = change, .version = 1, .result = LANDING_RESULT_TAKEN};
    CHECK_EQ_U64(test, intake_kit_fold(INTAKE_BIND_ANSWERED, &answer, sizeof answer), EVTEST_OK);
    CHECK_EQ_U64(test, intake_find(intake_kit_book(), change)->yes.reader_count, 0);
    CHECK_EQ_U64(test, seat_of(change), 0);
}

static void t_the_class(ctest_t *test) {
    uint32_t change = offered(test);
    landing_joined joined;
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_READER);
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_NOT);
    CHECK(test, intake_kit_out(INTAKE_BIND_JOINED, 0, &joined, sizeof joined) && joined.class == LANDING_CLASS_USUAL);
    event.class = LANDING_CLASS_PRODUCTION;
    CHECK_EQ_U64(test, intake_kit_agree(&event).result, LANDING_RESULT_TAKEN);
    CHECK(test, intake_kit_out(INTAKE_BIND_JOINED, 0, &joined, sizeof joined));
    CHECK(test, joined.class == LANDING_CLASS_PRODUCTION && joined.seat == 1 && seat_of(change) == 1);
    CHECK_EQ_U64(test, intake_kit_agree(&event).result, LANDING_RESULT_TAKEN_ALREADY);
    CHECK(test, intake_kit_count(INTAKE_BIND_JOINED) == 0 && intake_kit_folds_again());
}

static void t_who_offers_is_known(ctest_t *test) {
    CHECK(test, intake_kit_open());
    landing_brought brought = intake_kit_offer(WORD, WORD);
    brought.run = (landing_key){0};
    CHECK_EQ_U64(test, intake_kit_bring(&brought).why, LANDING_REFUSED_NOT_FOR_PERSON);
    CHECK_EQ_U64(test, intake_on_the_way(intake_kit_book()), 0);
}

static void t_the_same_yes_twice(ctest_t *test) {
    uint32_t change = offered(test);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN_ALREADY);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_JOINED), 0);
}

static void t_kinds_that_give_no_place(ctest_t *test) {
    static const uint8_t folder[] = "lib/rain";
    uint32_t change = offered(test);
    struct {
        landing_agreed event;
        uint8_t folder[sizeof folder];
    } breaks = {.event = intake_kit_yes_of(change, INTAKE_KIT_READER)};
    memcpy(breaks.folder, folder, sizeof folder);
    breaks.event.folders = 1;
    breaks.event.folders_bytes = sizeof folder;
    CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_AGREED, &breaks, sizeof breaks.event + sizeof folder), EVTEST_OK);
    CHECK_EQ_U64(test, seat_of(change), 0);
    breaks.event.kind = LANDING_AGREES_BREAKS;
    CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_AGREED, &breaks, sizeof breaks.event + sizeof folder), EVTEST_OK);
    CHECK_EQ_U64(test, seat_of(change), 0);
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_READER);
    event.kind = LANDING_AGREES_READ_AFTER;
    event.takes_back = 1;
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_NOT_YET);
    event = intake_kit_yes_of(change, 0);
    event.run = (landing_key){0};
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_NO_CHANGE);
    CHECK_EQ_U64(test, seat_of(change), 0);
}

static void t_a_take_back_needs_a_reader(ctest_t *test) {
    CHECK(test, intake_kit_open());
    landing_brought brought = intake_kit_offer(WORD, WORD);
    brought.takes_back = 2;
    CHECK_EQ_U64(test, intake_kit_bring(&brought).why, LANDING_REFUSED_NO_LANDING);
    brought.takes_back = 1;
    uint32_t change = intake_kit_bring(&brought).change;
    CHECK(test, intake_kit_fits(change));
    CHECK_EQ_U64(test, seat_of(change), 0);
    landing_agreed event = intake_kit_yes_of(change, 0);
    event.run = (landing_key){0};
    event.kind = LANDING_AGREES_TAKEN_BACK;
    event.role = LANDING_ROLE_RULE;
    event.class = LANDING_CLASS_LATEST;
    event.takes_back = 1;
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_NOT_YET);
    CHECK_EQ_U64(test, seat_of(change), 0);
    CHECK_EQ_U64(test, intake_kit_yes(change).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, seat_of(change), 1);
}

static void t_the_author_of_the_version_before(ctest_t *test) {
    uint32_t change = offered(test);
    CHECK_EQ_U64(test, intake_kit_push_as(WORD, OTHER_WORD, INTAKE_KIT_OTHER_READER).version, 2);
    CHECK(test, intake_kit_fits(change));
    landing_agreed event = intake_kit_yes_of(change, INTAKE_KIT_AUTHOR + WORD);
    CHECK_EQ_U64(test, says(&event), LANDING_REFUSED_OWN_CHANGE);
    CHECK_EQ_U64(test, seat_of(change), 0);
}

CTEST_SUITE("intake_yes", {"the_author_of_the_version_before_says_no_yes", t_the_author_of_the_version_before},
            {"without_a_yes_nothing_joins", t_without_a_yes},
            {"a_yes_for_another_commit_gives_no_place", t_another_commit},
            {"a_yes_for_the_old_version_gives_no_place", t_the_old_version},
            {"a_yes_for_another_change_gives_no_place", t_another_change},
            {"the_author_says_no_yes_to_the_own_change", t_the_author},
            {"who_offered_the_same_commit_before_says_no_yes", t_the_first_author},
            {"the_author_of_an_older_version_says_no_yes_to_the_same_commit", t_the_author_of_an_older_version},
            {"the_author_says_no_yes_to_the_same_commit_under_another_word", t_the_author_under_another_word},
            {"an_owner_who_wrote_it_under_another_word_is_an_author", t_an_owner_who_wrote_it_under_another_word},
            {"a_wish_that_is_taken_is_no_yes", t_a_wish_is_no_yes},
            {"a_kind_that_is_taken_tomorrow_is_no_yes", t_a_kind_of_tomorrow_is_no_yes},
            {"the_class_a_yes_names_stands_with_the_place", t_the_class},
            {"a_change_of_nobody_is_not_taken", t_who_offers_is_known},
            {"the_same_yes_twice_is_one_yes", t_the_same_yes_twice},
            {"other_kinds_of_yes_give_no_place", t_kinds_that_give_no_place},
            {"a_change_that_only_calls_itself_a_take_back_waits_for_a_reader", t_a_take_back_needs_a_reader})
