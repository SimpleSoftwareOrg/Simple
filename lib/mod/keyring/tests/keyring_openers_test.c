#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/keyring/tests/keyring_bench.h"

enum { NEW_MACHINE = 7, SEED = 77, MINUTES_10 = 600, FIRST_THREE = 7 };

static const keyring_openers *openers(void) {
    return &keyring_bench_state()->openers;
}

static void t_no_machine_comes_in_without_a_touch(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, NEW_MACHINE, 0);
    keyring_opener_added added;
    acts_accepted yes;
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_ask(&wish, SEED));
    CHECK(test, keyring_bench_yes(&yes));
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_ACT_ASKED), 1);
    CHECK_EQ_U64(test, yes.kind, ACTS_MACHINE_IN);
    CHECK_EQ_U64(test, yes.asking_part, ACTS_PART_KEYS);
    CHECK_EQ_U64(test, yes.reference, yes.act - 1u);
    CHECK(test, keyring_bench_tick());
    CHECK(test, keyring_bench_tick());
    CHECK_EQ_U64(test, openers()->count, 3);
    CHECK_EQ_U64(test, keyring_bench_agree(&yes), ACTS_DONE);
    CHECK(test, keyring_bench_said(KEYRING_BENCH_OPENER_ADDED, 0, &added, sizeof added));
    CHECK_EQ_U64(test, added.act, yes.act);
    CHECK_EQ_U64(test, added.person, KEYRING_BENCH_OWNER);
    CHECK_EQ_U64(test, added.machine, NEW_MACHINE);
    CHECK_EQ_U64(test, openers()->count, 4);
    CHECK_EQ_U64(test, keyring_bench_state()->waiting.count, 0);
    CHECK(test, keyring_bench_tick());
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_OPENER_ADDED), 0);
}

static void t_an_opener_that_was_told_from_outside_changes_nothing(ctest_t *test) {
    struct {
        keyring_opener_added event;
        char tail[8];
    } record = {.event = {.act = 1, .person = 1, .opener = 9, .machine = 9, .kind = 1, .name_held = 1, .public_bytes = 4, .name_bytes = 4},
                .tail = "aaaaaaa"};
    keyring_opener_removed removed = {.act = 1, .opener = 1, .why = KEYRING_STOLEN};
    keyring_book_lock_wanted wanted = {.number = 900, .openers = 1, .why = 1};
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_step(KEYRING_BENCH_OPENER_ADDED, &record, sizeof record));
    CHECK_EQ_U64(test, openers()->count, 3);
    CHECK(test, keyring_bench_step(KEYRING_BENCH_OPENER_REMOVED, &removed, sizeof removed));
    CHECK_EQ_U64(test, openers()->count, 3);
    CHECK_EQ_U64(test, keyring_bench_state()->run.left[0], 0);
    CHECK(test, keyring_bench_step(KEYRING_BENCH_LOCK_WANTED, &wanted, sizeof wanted));
    CHECK(test, keyring_bench_state()->run.wanted_number < 900u);
}

static void t_the_text_gives_the_number_and_the_short_form(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, NEW_MACHINE, 0);
    char public_part[KEYRING_BENCH_PUBLIC];
    char short_form[KEYRING_SHORT_FORM_BYTES];
    const char *text;
    uint32_t length = 0;
    keyring_bench_public(SEED, public_part);
    CHECK(test, keyring_short_form(public_part, sizeof public_part, short_form));
    CHECK_EQ_U64(test, strlen(short_form), 24);
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_ask(&wish, SEED));
    text = keyring_bench_text(&length);
    CHECK(test, strncmp(text, "Machine 7 ", 10) == 0);
    CHECK(test, strstr(text, short_form) != NULL);
    CHECK(test, strstr(text, "robin") == NULL);
    CHECK(test, keyring_short_form("abc", 3, short_form));
    CHECK_EQ_STR(test, short_form, "ba78 16bf 8f01 cfea 4141");
}

static void t_a_public_part_that_was_changed_after_the_question_is_refused(ctest_t *test) {
    static keyring_waiting changed;
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, NEW_MACHINE, 0);
    acts_accepted yes;
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_ask(&wish, SEED));
    CHECK(test, keyring_bench_yes(&yes));
    changed = keyring_bench_state()->waiting;
    changed.rows[0].public_part[KEYRING_BENCH_PUBLIC - 1] ^= 1;
    CHECK(test, evtest_kit_preset(keyring_bench_kit(), "keyring.waiting", &changed, sizeof changed) == EVTEST_OK);
    CHECK_EQ_U64(test, keyring_bench_agree(&yes), ACTS_FAILED);
    CHECK_EQ_U64(test, openers()->count, 3);
    CHECK(test, keyring_bench_ask(&wish, SEED));
    CHECK(test, keyring_bench_yes(&yes));
    changed = keyring_bench_state()->waiting;
    changed.rows[0].machine++;
    CHECK(test, evtest_kit_preset(keyring_bench_kit(), "keyring.waiting", &changed, sizeof changed) == EVTEST_OK);
    CHECK_EQ_U64(test, keyring_bench_agree(&yes), ACTS_FAILED);
    CHECK_EQ_U64(test, openers()->count, 3);
}

static uint32_t agree_to(uint64_t act_more, uint64_t reference_more, uint8_t digest_other, int64_t later_us) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, NEW_MACHINE, 0);
    acts_accepted yes;
    if (!keyring_bench_open_ready() || !keyring_bench_ask(&wish, SEED) || !keyring_bench_yes(&yes)) return 99;
    yes.act += act_more;
    yes.reference += reference_more;
    yes.subject_digest[0] ^= digest_other;
    if (!keyring_bench_accept(&yes)) return 99;
    keyring_bench_at(keyring_bench_now() + later_us);
    return keyring_bench_tick() ? openers()->count : 99u;
}

static void t_a_yes_counts_only_for_its_own_question_and_in_time(ctest_t *test) {
    int64_t end_us = (int64_t)MINUTES_10 * KEYRING_BENCH_SECOND;
    CHECK_EQ_U64(test, agree_to(0, 0, 0, 0), 4);
    CHECK_EQ_U64(test, agree_to(1, 0, 0, 0), 3);
    CHECK_EQ_U64(test, agree_to(0, 1, 0, 0), 3);
    CHECK_EQ_U64(test, agree_to(0, 0, 1, 0), 3);
    CHECK_EQ_U64(test, agree_to(0, 0, 0, end_us - 1), 4);
    CHECK_EQ_U64(test, agree_to(0, 0, 0, end_us), 3);
    CHECK_EQ_U64(test, keyring_bench_state()->agreed.count, 0);
}

static void t_a_machine_lets_only_the_very_first_in_by_itself(ctest_t *test) {
    keyring_opener_asked first = keyring_bench_asking(KEYRING_MACHINE, 1, 0);
    keyring_opener_asked other = keyring_bench_asking(KEYRING_MACHINE, 2, 0);
    keyring_opener_asked paper = keyring_bench_asking(KEYRING_PAPER, 0, 0);
    acts_accepted yes;
    acts_accepted other_yes;
    first.asker_class = other.asker_class = paper.asker_class = KEYRING_ASKER_MACHINE;
    first.person = 0;
    CHECK(test, keyring_bench_open(false));
    CHECK(test, keyring_bench_ask(&first, 1));
    CHECK(test, keyring_bench_yes(&yes));
    CHECK(test, keyring_bench_ask(&other, 2));
    CHECK(test, keyring_bench_yes(&other_yes));
    CHECK_EQ_U64(test, openers()->count, 0);
    CHECK_EQ_U64(test, keyring_bench_agree(&yes), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_agree(&other_yes), ACTS_FAILED);
    CHECK(test, keyring_bench_ask(&other, 2));
    CHECK(test, !keyring_bench_yes(&other_yes));
    CHECK_EQ_U64(test, keyring_bench_let_in(&paper, 3), ACTS_DONE);
    other.asker_class = KEYRING_ASKER_AGENT;
    CHECK_EQ_U64(test, keyring_bench_let_in(&other, 2), ACTS_DONE);
}

static void t_the_same_machine_or_public_part_comes_in_once(ctest_t *test) {
    keyring_opener_asked again = keyring_bench_asking(KEYRING_MACHINE, 2, 0);
    keyring_opener_asked other = keyring_bench_asking(KEYRING_MACHINE, NEW_MACHINE, 0);
    keyring_opener_asked paper = keyring_bench_asking(KEYRING_PAPER, 0, 2);
    CHECK(test, keyring_bench_open_ready());
    CHECK_EQ_U64(test, keyring_bench_let_in(&again, SEED), 0);
    CHECK_EQ_U64(test, keyring_bench_let_in(&other, 3), 0);
    CHECK_EQ_U64(test, keyring_bench_let_in(&paper, 2), 0);
    CHECK_EQ_U64(test, keyring_bench_let_in(&other, SEED), ACTS_DONE);
}

static void t_a_question_that_does_not_fit_is_not_asked(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_PAPER, 1, 2);
    keyring_opener_asked replacing = keyring_bench_asking(KEYRING_MACHINE, NEW_MACHINE, 1);
    keyring_opener_asked no_paper = keyring_bench_asking(KEYRING_PAPER, 0, 1);
    keyring_opener_asked second_paper = keyring_bench_asking(KEYRING_PAPER, 0, 0);
    keyring_opener_asked good = keyring_bench_asking(KEYRING_MACHINE, NEW_MACHINE, 0);
    CHECK(test, keyring_bench_open_ready());
    CHECK_EQ_U64(test, keyring_bench_let_in(&wish, SEED), 0);
    CHECK_EQ_U64(test, keyring_bench_let_in(&replacing, SEED), 0);
    CHECK_EQ_U64(test, keyring_bench_state()->waiting.count, 0);
    CHECK_EQ_U64(test, keyring_bench_let_in(&no_paper, SEED), 0);
    CHECK_EQ_U64(test, keyring_bench_let_in(&second_paper, SEED), 0);
    CHECK_EQ_U64(test, keyring_bench_state()->waiting.count, 1);
    for (uint32_t index = 0; index < KEYRING_WAITING_MOST; index++) CHECK(test, keyring_bench_ask(&good, SEED + index));
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_ACT_ASKED), 1);
    CHECK_EQ_U64(test, keyring_bench_state()->waiting.count, KEYRING_WAITING_MOST);
    CHECK(test, keyring_bench_ask(&good, SEED));
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_ACT_ASKED), 0);
}

static void t_an_act_asked_from_outside_is_not_the_act_of_a_question(ctest_t *test) {
    keyring_opener_asked second_paper = keyring_bench_asking(KEYRING_PAPER, 0, 0);
    struct {
        acts_asked event;
        char text[8];
    } forged = {.event = {.until_us = INT64_MAX, .asker = 1, .kind = ACTS_PAPER_OPENER, .asker_class = KEYRING_ASKER_PERSON,
                          .asking_part = ACTS_PART_KEYS, .text_bytes = 8},
                .text = "forged."};
    CHECK(test, keyring_bench_open_ready());
    CHECK_EQ_U64(test, keyring_bench_let_in(&second_paper, SEED), 0);
    CHECK_EQ_U64(test, keyring_bench_state()->waiting.count, 1);
    forged.event.reference = keyring_bench_state()->waiting.rows[0].asked;
    CHECK(test, keyring_bench_step(KEYRING_BENCH_ACT_ASKED, &forged, sizeof forged));
    CHECK_EQ_U64(test, keyring_bench_state()->waiting.rows[0].act, 0);
}

static void t_the_33rd_opener_is_refused(ctest_t *test) {
    keyring_opener_asked wish;
    CHECK(test, keyring_bench_open_ready());
    for (uint16_t machine = 3; machine < KEYRING_OPENERS_MOST; machine++) {
        wish = keyring_bench_asking(KEYRING_MACHINE, machine, 0);
        CHECK_EQ_U64(test, keyring_bench_let_in(&wish, SEED + machine), ACTS_DONE);
    }
    wish = keyring_bench_asking(KEYRING_MACHINE, 99, 0);
    CHECK_EQ_U64(test, openers()->count, KEYRING_OPENERS_MOST);
    CHECK_EQ_U64(test, keyring_bench_let_in(&wish, 99), 0);
}

static void t_the_last_paper_opener_stays(ctest_t *test) {
    keyring_opener_asked other = keyring_bench_asking(KEYRING_PAPER, 0, 2);
    keyring_opener_removed removed = {.why = 0};
    keyring_book_lock_wanted wanted = {.why = 0};
    acts_accepted late;
    CHECK(test, keyring_bench_open_ready());
    CHECK_EQ_U64(test, keyring_bench_opener(2)->kind, KEYRING_PAPER);
    CHECK_EQ_U64(test, keyring_bench_take_out(2, KEYRING_GONE), ACTS_FAILED);
    CHECK_EQ_U64(test, keyring_bench_take_out(2, KEYRING_STOLEN), ACTS_FAILED);
    CHECK_EQ_U64(test, openers()->count, 3);
    CHECK(test, keyring_bench_ask(&other, SEED + 1u));
    CHECK(test, keyring_bench_yes(&late));
    CHECK_EQ_U64(test, late.kind, ACTS_PAPER_OPENER);
    CHECK_EQ_U64(test, keyring_bench_let_in(&other, SEED), ACTS_DONE);
    CHECK(test, keyring_bench_said(KEYRING_BENCH_OPENER_REMOVED, 0, &removed, sizeof removed));
    CHECK_EQ_U64(test, removed.opener, 2);
    CHECK_EQ_U64(test, removed.why, KEYRING_REPLACED);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_KEY_STALE), 0);
    CHECK(test, keyring_bench_said(KEYRING_BENCH_LOCK_WANTED, 0, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.why, KEYRING_LOCK_OPENER_REPLACED);
    CHECK_EQ_U64(test, wanted.openers, FIRST_THREE - 2 + 8);
    CHECK_EQ_U64(test, openers()->count, 3);
    CHECK(test, keyring_bench_opener(2) == NULL);
    CHECK_EQ_U64(test, keyring_bench_opener(4)->kind, KEYRING_PAPER);
    CHECK_EQ_U64(test, keyring_bench_agree(&late), ACTS_FAILED);
    CHECK_EQ_U64(test, keyring_bench_opener(4)->kind, KEYRING_PAPER);
}

static void t_a_yes_for_one_paper_replaces_no_later_one(ctest_t *test) {
    keyring_opener_asked other = keyring_bench_asking(KEYRING_PAPER, 0, 2);
    acts_accepted late;
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_ask(&other, SEED));
    CHECK(test, keyring_bench_yes(&late));
    CHECK_EQ_U64(test, keyring_bench_let_in(&other, SEED + 1u), ACTS_DONE);
    CHECK(test, keyring_bench_lock(50, FIRST_THREE - 2 + 8));
    keyring_bench_at(keyring_bench_now() + KEYRING_BENCH_SECOND);
    other.replaces = 4;
    CHECK_EQ_U64(test, keyring_bench_let_in(&other, SEED + 2u), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_opener(2)->kind, KEYRING_PAPER);
    CHECK_EQ_U64(test, keyring_bench_agree(&late), ACTS_FAILED);
    CHECK(test, keyring_bench_opener(2) != NULL);
}

static void t_the_end_of_an_act_ends_the_question(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, NEW_MACHINE, 0);
    acts_ended ended = {.how = ACTS_REFUSED, .asking_part = ACTS_PART_MONEY};
    acts_accepted yes;
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_ask(&wish, SEED));
    CHECK(test, keyring_bench_yes(&yes));
    ended.act = yes.act;
    ended.reference = yes.reference;
    CHECK(test, keyring_bench_step(KEYRING_BENCH_ACT_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, keyring_bench_state()->waiting.count, 1);
    ended.asking_part = ACTS_PART_KEYS;
    CHECK(test, keyring_bench_step(KEYRING_BENCH_ACT_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, keyring_bench_state()->waiting.count, 0);
    CHECK_EQ_U64(test, keyring_bench_agree(&yes), ACTS_FAILED);
}

static void t_an_act_of_another_asker_is_left_alone(ctest_t *test) {
    acts_accepted yes = {.kind = ACTS_KEY};
    CHECK(test, keyring_bench_open_ready());
    yes = keyring_bench_yes_out(1, KEYRING_GONE);
    yes.kind = ACTS_KEY;
    CHECK_EQ_U64(test, keyring_bench_agree(&yes), 0);
    CHECK_EQ_U64(test, keyring_bench_state()->agreed.count, 0);
    yes = keyring_bench_yes_out(1, KEYRING_GONE);
    yes.asking_part = ACTS_PART_MONEY;
    CHECK_EQ_U64(test, keyring_bench_agree(&yes), 0);
    CHECK_EQ_U64(test, openers()->count, 3);
}

CTEST_SUITE("keyring_openers", {"no_machine_comes_in_without_a_touch", t_no_machine_comes_in_without_a_touch},
            {"an_opener_that_was_told_from_outside_changes_nothing", t_an_opener_that_was_told_from_outside_changes_nothing},
            {"the_text_gives_the_number_and_the_short_form", t_the_text_gives_the_number_and_the_short_form},
            {"a_public_part_that_was_changed_after_the_question_is_refused", t_a_public_part_that_was_changed_after_the_question_is_refused},
            {"a_yes_counts_only_for_its_own_question_and_in_time", t_a_yes_counts_only_for_its_own_question_and_in_time},
            {"a_machine_lets_only_the_very_first_in_by_itself", t_a_machine_lets_only_the_very_first_in_by_itself},
            {"the_same_machine_or_public_part_comes_in_once", t_the_same_machine_or_public_part_comes_in_once},
            {"a_question_that_does_not_fit_is_not_asked", t_a_question_that_does_not_fit_is_not_asked},
            {"an_act_asked_from_outside_is_not_the_act_of_a_question", t_an_act_asked_from_outside_is_not_the_act_of_a_question},
            {"the_33rd_opener_is_refused", t_the_33rd_opener_is_refused},
            {"the_last_paper_opener_stays", t_the_last_paper_opener_stays},
            {"a_yes_for_one_paper_replaces_no_later_one", t_a_yes_for_one_paper_replaces_no_later_one},
            {"the_end_of_an_act_ends_the_question", t_the_end_of_an_act_ends_the_question},
            {"an_act_of_another_asker_is_left_alone", t_an_act_of_another_asker_is_left_alone})
