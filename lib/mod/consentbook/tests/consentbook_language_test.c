#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/consentbook/tests/consentbook_bench.h"

enum { BOTH = CONSENTBOOK_USE_AND_TAPS, LINE = CONSENTBOOK_BENCH_LINE_BYTES };

static const consentbook_person *const visitor = &consentbook_bench_visitor;
static consentbook_bench_sheet before;
static consentbook_bench_sheet after;

static const uint8_t pinned[CONSENTBOOK_DIGEST_BYTES] = {
    0xba, 0xd2, 0x5e, 0x5e, 0xc2, 0x8f, 0x6b, 0xfc, 0xd4, 0x1a, 0xed, 0x5a, 0x9b, 0xd9, 0x4d, 0x02,
    0x06, 0x65, 0xcd, 0x4e, 0x68, 0x75, 0x31, 0x50, 0x7f, 0x61, 0x38, 0x27, 0xb8, 0xe4, 0xe4, 0xa6,
};

static consentbook_settings in_force(uint8_t word, const consentbook_bench_sheet *sheet) {
    consentbook_settings settings = consentbook_bench_settings(word, 0);
    memcpy(settings.text, sheet->digest, sizeof settings.text);
    return settings;
}

static void clear(consentbook_bench_sheet *sheet) {
    memset(sheet, 0, sizeof *sheet);
}

static void write_two(consentbook_bench_sheet *sheet, char bulgarian, char english) {
    clear(sheet);
    consentbook_bench_add_line(sheet, "bg", bulgarian);
    consentbook_bench_add_line(sheet, "en", english);
}

static void write_three(consentbook_bench_sheet *sheet, char bulgarian, char german, char english) {
    clear(sheet);
    consentbook_bench_add_line(sheet, "bg", bulgarian);
    consentbook_bench_add_line(sheet, "de", german);
    consentbook_bench_add_line(sheet, "en", english);
}

static uint8_t say(uint8_t sorts, uint8_t answer, const char *language, const consentbook_bench_sheet *sheet) {
    consentbook_wanted event = consentbook_bench_asked(visitor, sorts, answer, 0);
    memcpy(event.text, sheet->digest, sizeof event.text);
    memcpy(event.language, language, sizeof event.language);
    return consentbook_bench_send(&event, consentbook_bench_t0);
}

static bool answer_then_change(uint8_t answer, const char *language, uint8_t word) {
    const consentbook_settings first = in_force(CONSENTBOOK_ASK, &before);
    const consentbook_settings second = in_force(word, &after);
    return consentbook_bench_open(&first) && say(BOTH, answer, language, &before) == CONSENTBOOK_TAKEN &&
           consentbook_bench_restart(&second);
}

static consentbook_lists lists_of(core_str_t answered, core_str_t now) {
    return (consentbook_lists){.in_force = now, .answered = {answered, answered}};
}

static void expect_word(ctest_t *test, const consentbook_lists *lists, uint8_t word) {
    CHECK_EQ_U64(test, consentbook_bench_word_with(visitor, CONSENTBOOK_USE, lists), word);
    CHECK_EQ_U64(test, consentbook_bench_word_with(visitor, CONSENTBOOK_TAPS, lists), word);
}

static void expect_yes_then(ctest_t *test, const char *language, uint8_t word) {
    const consentbook_lists lists = lists_of(consentbook_bench_list(&before), consentbook_bench_list(&after));
    CHECK(test, answer_then_change(CONSENTBOOK_YES, language, CONSENTBOOK_ASK));
    expect_word(test, &lists, word);
}

static void t_another_language_added_keeps_the_yes(ctest_t *test) {
    static consentbook_settings settings;
    static consentbook_reading from;
    static consentbook_view view;
    write_two(&before, '1', '2');
    write_three(&after, '1', '3', '2');
    settings = in_force(CONSENTBOOK_ASK, &after);
    expect_yes_then(test, "en", CONSENTBOOK_ON);
    expect_yes_then(test, "bg", CONSENTBOOK_ON);
    from.settings = &settings;
    from.book = consentbook_bench_book();
    from.lists = lists_of(consentbook_bench_list(&before), consentbook_bench_list(&after));
    consentbook_look(&from, visitor, &view);
    CHECK(test, view.words[0] == CONSENTBOOK_ON && view.words[1] == CONSENTBOOK_ON);
    CHECK_EQ_MEM(test, view.answers[0].text, CONSENTBOOK_DIGEST_BYTES, before.digest, CONSENTBOOK_DIGEST_BYTES);
}

static void t_the_own_language_changed_asks_again(ctest_t *test) {
    write_two(&before, '1', '2');
    write_two(&after, '9', '2');
    expect_yes_then(test, "bg", CONSENTBOOK_ASK);
    expect_yes_then(test, "en", CONSENTBOOK_ON);
    write_two(&after, '1', '2');
    after.signs[LINE - 2] = '0';
    consentbook_bench_seal(&after);
    expect_yes_then(test, "bg", CONSENTBOOK_ASK);
    expect_yes_then(test, "en", CONSENTBOOK_ON);
}

static void t_the_own_language_taken_away_asks_again(ctest_t *test) {
    write_two(&before, '1', '2');
    clear(&after);
    consentbook_bench_add_line(&after, "en", '2');
    expect_yes_then(test, "bg", CONSENTBOOK_ASK);
    expect_yes_then(test, "en", CONSENTBOOK_ON);
}

static void t_an_unknown_language_asks_again(ctest_t *test) {
    write_two(&before, '1', '2');
    write_three(&after, '1', '3', '2');
    expect_yes_then(test, "\0\0", CONSENTBOOK_ASK);
    expect_yes_then(test, "de", CONSENTBOOK_ASK);
    expect_yes_then(test, "zz", CONSENTBOOK_ASK);
}

static void t_a_missing_old_list_asks_again(ctest_t *test) {
    const core_str_t none = {.ptr = NULL};
    consentbook_lists lists;
    write_two(&before, '1', '2');
    write_three(&after, '1', '3', '2');
    expect_yes_then(test, "bg", CONSENTBOOK_ON);
    lists = lists_of(none, consentbook_bench_list(&after));
    expect_word(test, &lists, CONSENTBOOK_ASK);
    lists = lists_of(consentbook_bench_list(&before), none);
    expect_word(test, &lists, CONSENTBOOK_ASK);
    expect_word(test, &consentbook_bench_no_lists, CONSENTBOOK_ASK);
}

static void t_the_list_of_another_set_asks_again(ctest_t *test) {
    static consentbook_bench_sheet other;
    consentbook_lists lists;
    write_two(&before, '9', '2');
    write_two(&after, '1', '2');
    write_two(&other, '1', '4');
    expect_yes_then(test, "bg", CONSENTBOOK_ASK);
    lists = lists_of(consentbook_bench_list(&other), consentbook_bench_list(&after));
    expect_word(test, &lists, CONSENTBOOK_ASK);
    write_two(&other, '9', '4');
    lists = lists_of(consentbook_bench_list(&before), consentbook_bench_list(&other));
    expect_word(test, &lists, CONSENTBOOK_ASK);
}

typedef struct fault {
    uint32_t place;
    char sign;
} fault;

static const fault faults[] = {
    {LINE, 'E'},     {LINE, '`'},     {LINE + 1, '{'}, {LINE + 2, '\t'}, {LINE + 3, 'A'},     {LINE + 3, 'g'},
    {LINE + 3, '/'}, {LINE + 3, ':'}, {LINE + 3, '`'}, {LINE + 66, 'G'}, {2 * LINE - 1, ' '}, {2 * LINE - 1, '\r'},
};

static void expect_faulty(ctest_t *test, consentbook_bench_sheet *sheet, const fault *wrong) {
    const char kept = sheet->signs[wrong->place];
    sheet->signs[wrong->place] = wrong->sign;
    consentbook_bench_seal(sheet);
    expect_yes_then(test, "bg", CONSENTBOOK_ASK);
    sheet->signs[wrong->place] = kept;
    consentbook_bench_seal(sheet);
}

static void expect_length(ctest_t *test, consentbook_bench_sheet *sheet, uint32_t length) {
    const uint32_t kept = sheet->length;
    sheet->length = length;
    consentbook_bench_seal(sheet);
    expect_yes_then(test, "bg", CONSENTBOOK_ASK);
    sheet->length = kept;
    consentbook_bench_seal(sheet);
}

static void t_a_list_of_another_form_asks_again(ctest_t *test) {
    write_two(&before, '1', '2');
    write_two(&after, '1', '3');
    for (uint32_t index = 0; index < sizeof faults / sizeof faults[0]; index++) {
        expect_faulty(test, &before, &faults[index]);
        expect_faulty(test, &after, &faults[index]);
    }
    expect_length(test, &before, 2 * LINE - 1);
    expect_length(test, &before, 2 * LINE + 1);
    expect_length(test, &after, 2 * LINE - 1);
    expect_length(test, &after, 2 * LINE + 1);
    expect_yes_then(test, "bg", CONSENTBOOK_ON);
}

static void t_the_languages_stand_in_the_order_of_the_letters(ctest_t *test) {
    static const char *const second[] = {"bg", "bf", "ag", "az"};
    write_two(&after, '1', '3');
    for (uint32_t index = 0; index < sizeof second / sizeof second[0]; index++) {
        clear(&before);
        consentbook_bench_add_line(&before, "bg", '1');
        consentbook_bench_add_line(&before, second[index], '2');
        expect_yes_then(test, "bg", CONSENTBOOK_ASK);
    }
    clear(&before);
    consentbook_bench_add_line(&before, "bg", '1');
    consentbook_bench_add_line(&before, "bh", '2');
    consentbook_bench_add_line(&before, "ca", '2');
    expect_yes_then(test, "bg", CONSENTBOOK_ON);
}

static void t_each_sort_has_the_list_of_its_own_answer(ctest_t *test) {
    static consentbook_bench_sheet third;
    consentbook_lists lists;
    consentbook_settings settings;
    write_two(&before, '1', '2');
    write_two(&after, '1', '3');
    write_two(&third, '1', '4');
    settings = in_force(CONSENTBOOK_ASK, &third);
    CHECK(test, answer_then_change(CONSENTBOOK_YES, "bg", CONSENTBOOK_ASK));
    CHECK_EQ_U64(test, say(CONSENTBOOK_TAPS, CONSENTBOOK_YES, "bg", &after), CONSENTBOOK_TAKEN);
    CHECK(test, consentbook_bench_restart(&settings));
    lists = (consentbook_lists){.in_force = consentbook_bench_list(&third),
                                .answered = {consentbook_bench_list(&before), consentbook_bench_list(&after)}};
    expect_word(test, &lists, CONSENTBOOK_ON);
    lists.answered[0] = consentbook_bench_list(&after);
    CHECK_EQ_U64(test, consentbook_bench_word_with(visitor, CONSENTBOOK_USE, &lists), CONSENTBOOK_ASK);
    CHECK_EQ_U64(test, consentbook_bench_word_with(visitor, CONSENTBOOK_TAPS, &lists), CONSENTBOOK_ON);
}

static void t_lists_change_neither_a_no_nor_a_switch_that_is_off(ctest_t *test) {
    consentbook_lists lists;
    write_two(&before, '1', '2');
    write_two(&after, '1', '3');
    lists = lists_of(consentbook_bench_list(&before), consentbook_bench_list(&after));
    CHECK(test, answer_then_change(CONSENTBOOK_NO, "bg", CONSENTBOOK_ASK));
    expect_word(test, &lists, CONSENTBOOK_OFF);
    CHECK(test, answer_then_change(CONSENTBOOK_YES, "bg", CONSENTBOOK_OFF));
    expect_word(test, &lists, CONSENTBOOK_OFF);
}

static void t_the_digest_of_a_set_is_the_sha_256_of_its_list(ctest_t *test) {
    write_two(&before, '1', '2');
    write_two(&after, '1', '3');
    memcpy(before.digest, pinned, sizeof before.digest);
    expect_yes_then(test, "bg", CONSENTBOOK_ON);
}

CTEST_SUITE("consentbook_language",
            {"another_language_added_keeps_the_yes", t_another_language_added_keeps_the_yes},
            {"the_own_language_changed_asks_again", t_the_own_language_changed_asks_again},
            {"the_own_language_taken_away_asks_again", t_the_own_language_taken_away_asks_again},
            {"an_unknown_language_asks_again", t_an_unknown_language_asks_again},
            {"a_missing_old_list_asks_again", t_a_missing_old_list_asks_again},
            {"the_list_of_another_set_asks_again", t_the_list_of_another_set_asks_again},
            {"a_list_of_another_form_asks_again", t_a_list_of_another_form_asks_again},
            {"the_languages_stand_in_the_order_of_the_letters", t_the_languages_stand_in_the_order_of_the_letters},
            {"each_sort_has_the_list_of_its_own_answer", t_each_sort_has_the_list_of_its_own_answer},
            {"lists_change_neither_a_no_nor_a_switch_that_is_off", t_lists_change_neither_a_no_nor_a_switch_that_is_off},
            {"the_digest_of_a_set_is_the_sha_256_of_its_list", t_the_digest_of_a_set_is_the_sha_256_of_its_list})
