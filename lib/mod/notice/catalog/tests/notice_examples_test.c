#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "lib/rt/evcat/evcat.h"

enum { FIXED = sizeof(notice_raise), HEX = 2 * FIXED + 1 };

enum { REVIEW, LIVE_FOR_ONE, UNKNOWN_END, MOCKUPS, USED_UP, LOST_MACHINE, FINISHED, EXAMPLES };

typedef struct example {
    notice_raise raise;
    const char *title;
    const char *words;
    const char *choices[NOTICE_CHOICES_MOST];
    const char *bytes;
} example;

static const example examples[] = {
    {.raise = {.subject = {103, 18, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1}, .source = 90101, .source_system = 7, .kind = 2, .opens = 2, .opens_number = 4711,
               .person = 3, .holds_up = 2, .project = 2},
     .title = "Why imports are slow",
     .words = "Ready for review. Round 2: 3 remarks answered. Without an answer it waits here.",
     .bytes = "67120000000000000100000001000000f55f01000000000067120000000000000300000000000000"
              "00000000020000000200000000000000020014004f00000007020000000000000000000000000000"},
    {.raise = {.subject = {104, 18, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1}, .source = 90150, .source_system = 7, .kind = 1, .opens = 2, .opens_number = 4712,
               .person = 3, .place = 5, .project = 2, .state = NOTICE_STATE_LIVE},
     .title = "Colours in the calendar",
     .words = "Live, only for you. You see it in the calendar. Nobody else has it yet. It stays here until you answer.",
     .bytes = "68120000000000000100000001000000266001000000000068120000000000000300000005000000"
              "00000000000000000200000000000000010017006700000007020000000000010000000000000000"},
    {.raise = {.subject = {88, 0, 0, 0, 0, 0, 0, 0, 2}, .source = 90202, .source_system = 2, .kind = 30, .opens = 6, .opens_number = 88,
               .holds_up = 1, .choices = 3},
     .title = "Nobody knows whether the upload of run 88 happened",
     .words = "The program ended before its answer came. It is not done again by itself.",
     .choices = {"It happened", "It did not, do it again", "Leave it"},
     .bytes = "580000000000000002000000000000005a6001000000000058000000000000000000000000000000"
              "000000000100000000000000000000001e00320049002d0002060003000000000000000000000000"},
    {.raise = {.subject = {105, 18, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1}, .source = 90260, .source_system = 7, .kind = 4, .opens = 2, .opens_number = 4713,
               .person = 3, .place = 6, .until_s = 1900086400, .holds_up = 1, .project = 3},
     .title = "List of guests",
     .words = "3 mockups to look at. After one day the first one is built and marked \"nobody has looked\".",
     .bytes = "69120000000000000100000001000000946001000000000069120000000000000300000006000000"
              "8004417101000000030000000000000004000e005a00000007020000000000000000000000000000"},
    {.raise = {.subject = {2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 1}, .source = 90311, .source_system = 8, .kind = 12, .opens = 5, .opens_number = 2,
               .person = 1, .until_s = 1900190800, .holds_up = 4},
     .title = "Account 2 is used up for this week",
     .words = "4 pieces of work wait for it or go to another account.",
     .bytes = "02000000000000000200000001000000c76001000000000002000000000000000100000000000000"
              "509c42710400000000000000000000000c0022003600000008050000000000000000000000000000"},
    {.raise = {.subject = {3}, .source = 90377, .source_system = 9, .kind = 20, .opens = 4, .opens_number = 3},
     .title = "Machine 3 does not answer",
     .words = "Its 5 pieces of work run on other machines now. Look at the machine.",
     .bytes = "03000000000000000000000000000000096101000000000003000000000000000000000000000000"
              "00000000000000000000000000000000140019004400000009040000000000000000000000000000"},
    {.raise = {.subject = {82, 18, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1}, .source = 90415, .source_system = 7, .kind = 40, .opens = 1, .opens_number = 4690,
               .person = 3, .project = 2},
     .title = "Export of the calendar",
     .words = "Done. It is in use by everybody.",
     .bytes = "521200000000000001000000010000002f6101000000000052120000000000000300000000000000"
              "00000000000000000200000000000000280016002000000007010000000000000000000000000000"},
};

static unsigned char payload[FIXED + NOTICE_TAIL_MOST];

static uint32_t put_text(uint32_t place, const char *text) {
    size_t length = strlen(text);
    memcpy(payload + place, text, length);
    return place + (uint32_t)length;
}

static uint32_t build(const example *from) {
    notice_raise raise = from->raise;
    uint32_t words = put_text(FIXED, from->title);
    uint32_t choices = put_text(words, from->words);
    uint32_t end = choices;
    for (uint8_t index = 0; index < raise.choices; index++) {
        end = put_text(end, from->choices[index]);
        payload[end++] = '\n';
    }
    raise.title_bytes = (uint16_t)(words - FIXED);
    raise.words_bytes = (uint16_t)(choices - words);
    raise.choices_bytes = (uint16_t)(end - choices);
    memcpy(payload, &raise, sizeof raise);
    return end;
}

static void t_the_seven_examples_have_these_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof examples / sizeof examples[0], EXAMPLES);
    for (size_t index = 0; index < EXAMPLES; index++) {
        char text[HEX] = {0};
        uint32_t length = build(&examples[index]);
        for (size_t byte = 0; byte < FIXED; byte++) {
            CHECK_EQ_I64(test, snprintf(text + 2 * byte, HEX - 2 * byte, "%02x", payload[byte]), 2);
        }
        CHECK_EQ_STR(test, text, examples[index].bytes);
        CHECK_EQ_I64(test, evcat_layout(&notice_raise_entry, payload, length), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_values(&notice_raise_entry, payload, length), EVCAT_VALID);
    }
}

static void t_the_examples_hold_together(ctest_t *test) {
    for (size_t index = 0; index < EXAMPLES; index++) {
        notice_raise raise;
        build(&examples[index]);
        memcpy(&raise, payload, sizeof raise);
        CHECK(test, notice_raise_holds(&raise));
        CHECK_EQ_U64(test, raise.facts, 0);
    }
}

static void expect_text(ctest_t *test, const ev_bytes *part, const char *want) {
    size_t length = want == NULL ? 0 : strlen(want);
    CHECK_EQ_U64(test, part->len, length);
    if (length > 0 && part->len == length) CHECK(test, memcmp(part->bytes, want, length) == 0);
}

static void t_the_examples_give_their_texts_back(ctest_t *test) {
    for (size_t index = 0; index < EXAMPLES; index++) {
        const example *from = &examples[index];
        uint32_t length = build(from);
        ev_bytes tail = {.bytes = payload + FIXED, .len = length - FIXED};
        notice_raise raise;
        notice_texts texts;
        memcpy(&raise, payload, sizeof raise);
        CHECK(test, notice_texts_read(&raise, tail, &texts));
        expect_text(test, &texts.title, from->title);
        expect_text(test, &texts.words, from->words);
        for (size_t choice = 0; choice < NOTICE_CHOICES_MOST; choice++) {
            expect_text(test, &texts.choices[choice], from->choices[choice]);
        }
    }
}

static void t_the_examples_say_what_the_design_asks(ctest_t *test) {
    const notice_raise *live = &examples[LIVE_FOR_ONE].raise;
    const notice_raise *unknown = &examples[UNKNOWN_END].raise;
    CHECK(test, live->person != 0 && live->place != 0 && live->project != 0);
    CHECK_EQ_U64(test, live->state, NOTICE_STATE_LIVE);
    CHECK_EQ_U64(test, live->until_s, 0);
    CHECK_EQ_U64(test, examples[REVIEW].raise.until_s, 0);
    CHECK_EQ_U64(test, unknown->choices, 3);
    CHECK_EQ_U64(test, unknown->can_undo + unknown->proposal + unknown->until_s, 0);
    CHECK(test, examples[MOCKUPS].raise.until_s != 0);
    CHECK_EQ_U64(test, examples[MOCKUPS].raise.state, NOTICE_STATE_NOT_KNOWN);
    CHECK(test, examples[USED_UP].raise.until_s != 0);
    CHECK_EQ_U64(test, examples[LOST_MACHINE].raise.person, 0);
    CHECK_EQ_U64(test, examples[FINISHED].raise.choices, 0);
}

CTEST_SUITE("notice_examples",
            {"the_seven_examples_have_these_bytes", t_the_seven_examples_have_these_bytes},
            {"the_examples_hold_together", t_the_examples_hold_together},
            {"the_examples_give_their_texts_back", t_the_examples_give_their_texts_back},
            {"the_examples_say_what_the_design_asks", t_the_examples_say_what_the_design_asks})
