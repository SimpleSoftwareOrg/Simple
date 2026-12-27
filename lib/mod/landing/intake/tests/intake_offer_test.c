#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/intake/tests/intake_kit.h"

enum { WORD = 5, OTHER_WORD = 6, PERSON = 31 };

static void t_starts_together(ctest_t *test) {
    static const uint8_t folder[] = "lib/rain";
    struct {
        landing_brought event;
        uint8_t folder[sizeof folder];
    } brought;
    landing_offered offered;
    CHECK(test, intake_kit_open());
    brought.event = intake_kit_offer(WORD, WORD);
    brought.event.folders = 1;
    brought.event.folders_bytes = sizeof folder;
    memcpy(brought.folder, folder, sizeof folder);
    CHECK_EQ_U64(test, intake_kit_step(INTAKE_BIND_BROUGHT, &brought, sizeof brought.event + sizeof folder), EVTEST_OK);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_OFFERED), 1);
    CHECK_EQ_U64(test, intake_kit_count(INTAKE_BIND_FIT_WANTED), 1);
    CHECK(test, intake_kit_out(INTAKE_BIND_OFFERED, 0, &offered, sizeof offered));
    ev_bytes tail = intake_kit_tail(INTAKE_BIND_OFFERED, 0, sizeof offered);
    CHECK_EQ_MEM(test, tail.bytes, tail.len, folder, sizeof folder);
    CHECK_EQ_MEM(test, offered.commit, 32, brought.event.commit, 32);
    CHECK(test, offered.brought != 0 && offered.item.seq == WORD && offered.run.seq == INTAKE_KIT_AUTHOR + WORD);
}

static void t_asks_for_a_trial_on_latest(ctest_t *test) {
    landing_fit_wanted wanted;
    landing_fit_row row;
    CHECK(test, intake_kit_open());
    uint32_t change = intake_kit_push(WORD, WORD).change;
    CHECK(test, intake_kit_out(INTAKE_BIND_FIT_WANTED, 0, &wanted, sizeof wanted));
    ev_bytes tail = intake_kit_tail(INTAKE_BIND_FIT_WANTED, 0, sizeof wanted);
    CHECK_EQ_U64(test, tail.len, sizeof row);
    memcpy(&row, tail.bytes, sizeof row);
    CHECK(test, wanted.on_landing == 1 && wanted.changes == 1 && wanted.what == LANDING_FIT_TREES);
    CHECK_EQ_MEM(test, wanted.on_commit, 32, intake_kit_latest()->commit, 32);
    CHECK(test, row.change == change && row.version == 1);
    CHECK_EQ_MEM(test, row.commit, 32, intake_find(intake_kit_book(), change)->offer.commit, 32);
}

static void t_full(ctest_t *test) {
    CHECK(test, intake_kit_open());
    for (uint32_t word = 1; word <= INTAKE_CHANGES; word++) {
        if (intake_kit_push(word, word).result != LANDING_RESULT_TAKEN) CHECK_EQ_U64(test, word, 0);
    }
    CHECK_EQ_U64(test, intake_on_the_way(intake_kit_book()), INTAKE_CHANGES);
    CHECK_EQ_U64(test, intake_kit_push(900, 900).why, LANDING_REFUSED_FULL);
    CHECK_EQ_U64(test, intake_kit_push(3, 901).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_wish(7, LANDING_WISH_OUT).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, intake_kit_push(900, 900).change, INTAKE_CHANGES + 1);
}

static void t_projects_full(ctest_t *test) {
    CHECK(test, intake_kit_open());
    for (uint32_t project = 2; project <= INTAKE_PROJECTS; project++) {
        intake_kit_use(project);
        CHECK(test, intake_kit_moves(1));
    }
    CHECK_EQ_U64(test, intake_kit_push(WORD, WORD).result, LANDING_RESULT_TAKEN);
    intake_kit_use(INTAKE_PROJECTS + 1);
    CHECK_EQ_U64(test, intake_kit_push(WORD, WORD).why, LANDING_REFUSED_FULL);
    CHECK(test, intake_kit_moves(1) && intake_kit_latest()->landing == 0);
}

static landing_answered push_of(uint32_t person, uint32_t mark) {
    landing_brought brought = intake_kit_offer(WORD, mark);
    brought.item = (landing_key){0};
    brought.word_kind = LANDING_WORD_PUSH;
    brought.person = person;
    return intake_kit_bring(&brought);
}

static void t_words(ctest_t *test) {
    CHECK(test, intake_kit_open());
    uint32_t change = push_of(PERSON, 1).change;
    CHECK_EQ_U64(test, push_of(PERSON + 1, 2).why, LANDING_REFUSED_OTHER_PERSON);
    CHECK_EQ_U64(test, push_of(PERSON, 2).version, 2);
    CHECK(test, intake_kit_push(WORD, 3).change != change);
    CHECK_EQ_U64(test, intake_kit_wish(change, LANDING_WISH_OUT).result, LANDING_RESULT_TAKEN);
    CHECK_EQ_U64(test, push_of(PERSON + 1, 3).why, LANDING_REFUSED_OTHER_PERSON);
    landing_answered again = push_of(PERSON, 2);
    CHECK(test, again.change == change && again.version == 3);
    landing_brought other = intake_kit_offer(WORD, 9);
    other.item.epoch = 2;
    CHECK_EQ_U64(test, intake_kit_bring(&other).version, 1);
}

static void t_not_understood(ctest_t *test) {
    CHECK(test, intake_kit_open());
    landing_brought brought = intake_kit_offer(WORD, WORD);
    brought.item.seq = OTHER_WORD;
    CHECK_EQ_U64(test, intake_kit_bring(&brought).why, LANDING_REFUSED_NO_CHANGE);
    brought = intake_kit_offer(WORD, WORD);
    brought.word = 0;
    brought.word_kind = 0;
    brought.answer_to = 0;
    brought.source = LANDING_SOURCE_RULE;
    brought.class = LANDING_CLASS_LATEST;
    brought.takes_back = 1;
    CHECK_EQ_U64(test, intake_kit_bring(&brought).why, LANDING_REFUSED_NOT_YET);
    brought = intake_kit_offer(WORD, WORD);
    brought.id_bytes = 32;
    CHECK_EQ_U64(test, intake_kit_bring(&brought).why, LANDING_REFUSED_NO_CHANGE);
    CHECK_EQ_U64(test, intake_on_the_way(intake_kit_book()), 0);
}

CTEST_SUITE("intake_offer", {"review_and_trial_start_together", t_starts_together},
            {"the_trial_is_asked_for_on_latest", t_asks_for_a_trial_on_latest},
            {"the_257th_is_refused_and_taken_later", t_full}, {"the_33rd_project_is_refused", t_projects_full},
            {"a_word_leads_to_its_change", t_words}, {"an_offer_that_does_not_fit_together_is_refused", t_not_understood})
