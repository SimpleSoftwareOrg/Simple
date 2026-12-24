#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "lib/rt/evcat/evcat.h"

enum { KEY = 3, PERSON = 4, ACT = 90500, NOTE_ROOM = 2100 };

typedef struct length_case {
    uint32_t bytes;
    uint8_t text_seal;
    bool fits;
} length_case;

static unsigned char payload[sizeof(notice_kept) + NOTE_ROOM];

static bool stored(const ev_entry *entry, const void *fixed, uint32_t tail_bytes) {
    memset(payload, 'x', sizeof payload);
    memcpy(payload, fixed, entry->fixed_bytes);
    return evcat_layout(entry, payload, entry->fixed_bytes + tail_bytes) == EVCAT_VALID &&
           evcat_values(entry, payload, entry->fixed_bytes + tail_bytes) == EVCAT_VALID;
}

static bool raised(const notice_raise *raise) {
    return stored(&notice_raise_entry, raise, (uint32_t)raise->title_bytes + raise->words_bytes + raise->choices_bytes) &&
           notice_raise_holds(raise);
}

static notice_raise plain_raise(void) {
    return (notice_raise){.source = 1, .source_system = 1, .kind = 1, .title_bytes = 1};
}

static bool answered_with(uint8_t text_seal, uint16_t note_bytes, uint32_t person) {
    const notice_answer answer = {.number = 1, .change = 1, .way = NOTICE_WAY_OWN, .text_seal = text_seal, .note_bytes = note_bytes, .person = person};
    const notice_answered answered = {.number = 1, .source = 1, .source_system = 1, .kind = 1, .change = 1, .way = NOTICE_WAY_OWN,
                                      .text_seal = text_seal, .note_bytes = note_bytes, .person = person};
    bool both = notice_answer_holds(&answer) && stored(&notice_answer_entry, &answer, note_bytes);
    return both && notice_answered_holds(&answered) && stored(&notice_answered_entry, &answered, note_bytes);
}

static void t_without_choices_nothing_says_that_it_can_be_undone(ctest_t *test) {
    notice_raise raise = plain_raise();
    CHECK(test, raised(&raise));
    raise.can_undo = 1;
    CHECK(test, !raised(&raise));
    raise.choices = 1;
    raise.choices_bytes = 2;
    CHECK(test, raised(&raise));
    raise.can_undo = 0;
    CHECK(test, raised(&raise));
}

static void t_an_end_that_is_not_known_has_no_time(ctest_t *test) {
    notice_raise raise = plain_raise();
    raise.until_s = 1;
    CHECK(test, raised(&raise));
    raise.facts = NOTICE_FACTS_ALL - NOTICE_FACT_UNTIL_NOT_KNOWN;
    CHECK(test, raised(&raise));
    raise.facts = NOTICE_FACT_UNTIL_NOT_KNOWN;
    CHECK(test, !raised(&raise));
    raise.until_s = 0;
    CHECK(test, raised(&raise));
}

static void t_waiting_work_that_is_not_known_has_no_number(ctest_t *test) {
    notice_raise raise = plain_raise();
    raise.holds_up = 1;
    CHECK(test, raised(&raise));
    raise.facts = NOTICE_FACTS_ALL - NOTICE_FACT_HOLDS_UP_NOT_KNOWN;
    CHECK(test, raised(&raise));
    raise.facts = NOTICE_FACT_HOLDS_UP_NOT_KNOWN;
    CHECK(test, !raised(&raise));
    raise.holds_up = 0;
    CHECK(test, raised(&raise));
}

static void t_a_sealed_entry_names_the_person_of_the_key(ctest_t *test) {
    notice_raise raise = plain_raise();
    raise.title_bytes = NOTICE_SEAL_BYTES + 1;
    raise.text_seal = KEY;
    CHECK(test, !raised(&raise));
    raise.text_person = PERSON;
    CHECK(test, raised(&raise));
    raise.text_seal = 0;
    CHECK(test, !raised(&raise));
}

static void t_the_longest_texts_fit_when_each_is_sealed(ctest_t *test) {
    notice_raise raise = plain_raise();
    raise.title_bytes = 136;
    raise.words_bytes = 520;
    raise.choices = NOTICE_CHOICES_MOST;
    raise.choices_bytes = 405;
    CHECK(test, !raised(&raise));
    raise.text_seal = UINT8_MAX;
    raise.text_person = PERSON;
    CHECK(test, raised(&raise));
    const notice_kept kept = {.number = 1, .since_s = 1, .change = 1, .level = 1, .step = 1, .raise = raise};
    CHECK(test, stored(&notice_kept_entry, &kept, 136 + 520 + 405));
    CHECK(test, answered_with(UINT8_MAX, 2040, PERSON));
    CHECK(test, !answered_with(0, 2040, PERSON));
}

static void t_a_title_and_words_each_have_their_own_border(ctest_t *test) {
    static const notice_raise wrong[] = {
        {.title_bytes = 97}, {.title_bytes = 1, .words_bytes = 481},
        {.title_bytes = 40, .text_seal = KEY, .text_person = PERSON},
        {.title_bytes = 137, .text_seal = KEY, .text_person = PERSON},
        {.title_bytes = 41, .words_bytes = 40, .text_seal = KEY, .text_person = PERSON},
        {.title_bytes = 41, .words_bytes = 521, .text_seal = KEY, .text_person = PERSON}};
    static const notice_raise good[] = {
        {.title_bytes = 96, .words_bytes = 480}, {.title_bytes = 41, .text_seal = KEY, .text_person = PERSON},
        {.title_bytes = 136, .words_bytes = 41, .text_seal = KEY, .text_person = PERSON}};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK(test, !notice_raise_holds(&wrong[index]));
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) CHECK(test, notice_raise_holds(&good[index]));
}

static void t_a_seal_takes_forty_bytes_of_a_note(ctest_t *test) {
    static const length_case cases[] = {{0, 0, true}, {2000, 0, true}, {2001, 0, false}, {0, KEY, false},
                                        {40, KEY, false}, {41, KEY, true}, {2040, KEY, true}, {2041, KEY, false}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const length_case *length = &cases[index];
        CHECK_EQ_I64(test, answered_with(length->text_seal, (uint16_t)length->bytes, PERSON), length->fits);
    }
}

static void t_only_the_note_of_a_person_is_sealed(ctest_t *test) {
    CHECK(test, answered_with(0, 50, 0));
    CHECK(test, answered_with(KEY, 50, PERSON));
    CHECK(test, !answered_with(KEY, 50, 0));
}

static void t_an_act_belongs_to_an_answer_with_a_touch(ctest_t *test) {
    for (uint8_t way = NOTICE_WAY_OWN; way <= NOTICE_WAY_SILENCE; way++) {
        notice_answer answer = {.act = ACT, .way = way};
        notice_answered answered = {.act = ACT, .way = way};
        CHECK_EQ_I64(test, notice_answer_holds(&answer), way == NOTICE_WAY_TOUCH);
        CHECK_EQ_I64(test, notice_answered_holds(&answered), way == NOTICE_WAY_TOUCH);
        answer.act = 0;
        answered.act = 0;
        CHECK(test, notice_answer_holds(&answer) && notice_answered_holds(&answered));
    }
}

CTEST_SUITE("notice_checks",
            {"without_choices_nothing_says_that_it_can_be_undone", t_without_choices_nothing_says_that_it_can_be_undone},
            {"an_end_that_is_not_known_has_no_time", t_an_end_that_is_not_known_has_no_time},
            {"waiting_work_that_is_not_known_has_no_number", t_waiting_work_that_is_not_known_has_no_number},
            {"a_sealed_entry_names_the_person_of_the_key", t_a_sealed_entry_names_the_person_of_the_key},
            {"the_longest_texts_fit_when_each_is_sealed", t_the_longest_texts_fit_when_each_is_sealed},
            {"a_title_and_words_each_have_their_own_border", t_a_title_and_words_each_have_their_own_border},
            {"a_seal_takes_forty_bytes_of_a_note", t_a_seal_takes_forty_bytes_of_a_note},
            {"only_the_note_of_a_person_is_sealed", t_only_the_note_of_a_person_is_sealed},
            {"an_act_belongs_to_an_answer_with_a_touch", t_an_act_belongs_to_an_answer_with_a_touch})
