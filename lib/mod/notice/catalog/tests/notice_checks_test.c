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
    uint32_t plain_most;
    uint8_t seal;
    bool fits;
} length_case;

typedef struct way_case {
    uint8_t way;
    bool person;
    bool act;
    bool known;
} way_case;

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
    uint8_t way = person == 0 ? NOTICE_WAY_LEAD : NOTICE_WAY_OWN;
    const notice_answer answer = {.number = 1, .change = 1, .way = way, .text_seal = text_seal, .note_bytes = note_bytes, .person = person};
    const notice_answered answered = {.number = 1, .source = 1, .source_system = 1, .kind = 1, .change = 1, .way = way,
                                      .text_seal = text_seal, .note_bytes = note_bytes, .person = person};
    bool asked = notice_answer_holds(&answer) && stored(&notice_answer_entry, &answer, note_bytes);
    return asked && notice_answered_holds(&answered) && stored(&notice_answered_entry, &answered, note_bytes);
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
    static const uint8_t seals[][2] = {{0, 0}, {KEY, 0}, {0, KEY}, {KEY, KEY}};
    for (size_t index = 0; index < sizeof seals / sizeof seals[0]; index++) {
        notice_raise raise = plain_raise();
        bool sealed = index > 0;
        raise.title_bytes = 50;
        raise.words_bytes = 50;
        raise.text_seal = seals[index][0];
        raise.words_seal = seals[index][1];
        CHECK_EQ_I64(test, raised(&raise), !sealed);
        raise.text_person = PERSON;
        CHECK_EQ_I64(test, raised(&raise), sealed);
    }
}

static void t_a_sealed_title_stands_beside_plain_words(ctest_t *test) {
    notice_raise raise = plain_raise();
    raise.title_bytes = 136;
    raise.text_seal = KEY;
    raise.text_person = PERSON;
    CHECK(test, raised(&raise));
    raise.words_bytes = 1;
    CHECK(test, raised(&raise));
    raise.words_bytes = 480;
    CHECK(test, raised(&raise));
    raise.words_bytes = 481;
    CHECK(test, !raised(&raise));
    raise.words_seal = KEY + 1;
    CHECK(test, raised(&raise));
}

static void t_the_longest_texts_fit_when_each_is_sealed(ctest_t *test) {
    notice_raise raise = plain_raise();
    raise.title_bytes = 136;
    raise.words_bytes = 520;
    raise.choices = NOTICE_CHOICES_MOST;
    raise.choices_bytes = 405;
    CHECK(test, !raised(&raise));
    raise.text_seal = UINT8_MAX;
    raise.words_seal = UINT8_MAX;
    raise.text_person = PERSON;
    CHECK(test, raised(&raise));
    const notice_kept kept = {.number = 1, .since_s = 1, .change = 1, .level = 1, .step = 1, .raise = raise};
    CHECK(test, stored(&notice_kept_entry, &kept, 136 + 520 + 405));
}

static void t_a_seal_adds_28_bytes_and_has_room_for_40(ctest_t *test) {
    static const length_case cases[] = {{0, 96, 0, true}, {96, 96, 0, true}, {97, 96, 0, false}, {0, 96, KEY, false},
        {28, 96, KEY, false}, {29, 96, KEY, true}, {136, 96, KEY, true}, {137, 96, KEY, false}, {480, 480, 0, true},
        {481, 480, 0, false}, {520, 480, KEY, true}, {521, 480, KEY, false}, {UINT32_MAX, 480, KEY, false}};
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        const length_case *length = &cases[index];
        CHECK_EQ_I64(test, notice_text_fits(length->seal, length->bytes, length->plain_most), length->fits);
    }
}

static void t_a_sealed_yes_of_31_bytes_is_a_good_note(ctest_t *test) {
    CHECK(test, answered_with(KEY, 31, PERSON));
    CHECK(test, !answered_with(KEY, 28, PERSON));
    CHECK(test, !answered_with(KEY, 0, PERSON));
    CHECK(test, answered_with(KEY, 2040, PERSON));
    CHECK(test, answered_with(0, 2000, PERSON));
    CHECK(test, !answered_with(0, 2001, PERSON));
}

static void t_only_the_note_of_a_person_is_sealed(ctest_t *test) {
    CHECK(test, answered_with(0, 50, 0));
    CHECK(test, answered_with(KEY, 50, PERSON));
    CHECK(test, !answered_with(KEY, 50, 0));
}

static void t_each_way_needs_its_person_and_its_act(ctest_t *test) {
    static const way_case ways[] = {{0, false, false, false}, {NOTICE_WAY_OWN, true, false, true}, {NOTICE_WAY_TOUCH, true, true, true},
                                    {NOTICE_WAY_LEAD, false, false, true}, {NOTICE_WAY_SILENCE, false, false, true}, {5, false, false, false}};
    for (size_t index = 0; index < 4 * sizeof ways / sizeof ways[0]; index++) {
        const way_case *want = &ways[index / 4];
        bool person = (index & 1u) != 0;
        bool act = (index & 2u) != 0;
        bool holds = want->known && person == want->person && act == want->act;
        const notice_answer answer = {.act = act ? ACT : 0, .person = person ? PERSON : 0, .way = want->way};
        const notice_answered answered = {.act = answer.act, .person = answer.person, .way = want->way};
        const notice_repaired repaired = {.act = answer.act, .person = answer.person, .way = want->way};
        CHECK_EQ_I64(test, notice_way_holds(want->way, answer.person, answer.act), holds);
        CHECK_EQ_I64(test, notice_answered_holds(&answered), holds);
        CHECK_EQ_I64(test, notice_answer_holds(&answer), holds && want->way != NOTICE_WAY_SILENCE);
        CHECK_EQ_I64(test, notice_repaired_holds(&repaired), holds && want->way != NOTICE_WAY_SILENCE);
    }
}

CTEST_SUITE("notice_checks",
            {"without_choices_nothing_says_that_it_can_be_undone", t_without_choices_nothing_says_that_it_can_be_undone},
            {"an_end_that_is_not_known_has_no_time", t_an_end_that_is_not_known_has_no_time},
            {"waiting_work_that_is_not_known_has_no_number", t_waiting_work_that_is_not_known_has_no_number},
            {"a_sealed_entry_names_the_person_of_the_key", t_a_sealed_entry_names_the_person_of_the_key},
            {"a_sealed_title_stands_beside_plain_words", t_a_sealed_title_stands_beside_plain_words},
            {"the_longest_texts_fit_when_each_is_sealed", t_the_longest_texts_fit_when_each_is_sealed},
            {"a_seal_adds_28_bytes_and_has_room_for_40", t_a_seal_adds_28_bytes_and_has_room_for_40},
            {"a_sealed_yes_of_31_bytes_is_a_good_note", t_a_sealed_yes_of_31_bytes_is_a_good_note},
            {"only_the_note_of_a_person_is_sealed", t_only_the_note_of_a_person_is_sealed},
            {"each_way_needs_its_person_and_its_act", t_each_way_needs_its_person_and_its_act})
