#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/rt/evcat/evcat.h"

enum { FIXED = sizeof(notice_raise), CHOICE = 80, FIVE = 5 };

static unsigned char payload[FIXED + NOTICE_TAIL_MOST + 1];

static uint32_t put_choices(uint32_t place, const uint32_t *lengths, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        memset(payload + place, 'a' + index, lengths[index]);
        place += lengths[index];
        payload[place++] = '\n';
    }
    return place;
}

static uint32_t build(notice_raise raise, const uint32_t *lengths) {
    uint32_t place = FIXED + (uint32_t)raise.title_bytes + raise.words_bytes;
    uint32_t end;
    memset(payload, 0, sizeof payload);
    memset(payload + FIXED, 'T', raise.title_bytes);
    memset(payload + FIXED + raise.title_bytes, 'W', raise.words_bytes);
    end = put_choices(place, lengths, raise.choices);
    raise.source = 1;
    raise.source_system = 1;
    raise.kind = 1;
    raise.choices_bytes = (uint16_t)(end - place);
    memcpy(payload, &raise, sizeof raise);
    return end;
}

static bool stored(uint32_t length) {
    return evcat_layout(&notice_raise_entry, payload, length) == EVCAT_VALID &&
           evcat_values(&notice_raise_entry, payload, length) == EVCAT_VALID;
}

static bool reads(uint32_t length, notice_texts *texts) {
    notice_raise raise;
    ev_bytes tail = {.bytes = payload + FIXED, .len = length - FIXED};
    memcpy(&raise, payload, sizeof raise);
    return notice_texts_read(&raise, tail, texts);
}

static void expect_part(ctest_t *test, const ev_bytes *part, uint32_t place, uint32_t length) {
    CHECK(test, part->bytes == payload + FIXED + place);
    CHECK_EQ_U64(test, part->len, length);
}

static void expect_nothing(ctest_t *test, const notice_texts *texts) {
    static const notice_texts nothing;
    CHECK(test, memcmp(texts, &nothing, sizeof nothing) == 0);
}

static void t_an_entry_with_five_choices_of_eighty_bytes_fits(ctest_t *test) {
    static const uint32_t eighty[FIVE] = {CHOICE, CHOICE, CHOICE, CHOICE, CHOICE};
    notice_texts texts;
    uint32_t length = build((notice_raise){.title_bytes = 96, .words_bytes = 480, .choices = FIVE}, eighty);
    CHECK_EQ_U64(test, length, FIXED + 96 + 480 + 405);
    CHECK(test, stored(length));
    bool good = reads(length, &texts);
    CHECK(test, good);
    if (!good) return;
    expect_part(test, &texts.title, 0, 96);
    expect_part(test, &texts.words, 96, 480);
    for (uint32_t index = 0; index < FIVE; index++) {
        expect_part(test, &texts.choices[index], 96 + 480 + index * (CHOICE + 1), CHOICE);
        CHECK_EQ_U64(test, texts.choices[index].bytes[CHOICE - 1], 'a' + index);
    }
}

static void t_one_byte_more_in_the_choices_is_refused(ctest_t *test) {
    static const uint32_t longer[FIVE] = {CHOICE, CHOICE, CHOICE, CHOICE, CHOICE + 1};
    static const uint32_t one_long[FIVE] = {CHOICE + 1, CHOICE - 1, CHOICE, CHOICE, CHOICE};
    notice_texts texts;
    uint32_t length = build((notice_raise){.title_bytes = 1, .choices = FIVE}, longer);
    CHECK(test, !stored(length));
    CHECK(test, !reads(length, &texts));
    length = build((notice_raise){.title_bytes = 1, .choices = FIVE}, one_long);
    CHECK(test, stored(length));
    CHECK(test, !reads(length, &texts));
    expect_nothing(test, &texts);
}

static void t_six_choices_are_refused(ctest_t *test) {
    static const uint32_t six[FIVE + 1] = {1, 1, 1, 1, 1, 1};
    notice_texts texts;
    uint32_t length = build((notice_raise){.title_bytes = 1, .choices = FIVE}, six);
    CHECK(test, stored(length));
    CHECK(test, reads(length, &texts));
    length = build((notice_raise){.title_bytes = 1, .choices = FIVE + 1}, six);
    CHECK(test, !stored(length));
    CHECK(test, !reads(length, &texts));
    expect_nothing(test, &texts);
}

static void t_an_entry_may_have_a_title_alone(ctest_t *test) {
    notice_texts texts;
    uint32_t length = build((notice_raise){.title_bytes = 1}, NULL);
    CHECK(test, stored(length));
    CHECK(test, reads(length, &texts));
    expect_part(test, &texts.title, 0, 1);
    expect_part(test, &texts.words, 1, 0);
    CHECK_EQ_U64(test, texts.choices[0].len, 0);
    CHECK(test, !reads(FIXED, &texts));
    CHECK(test, !reads(length + 1u, &texts));
}

static void t_the_number_of_choices_must_be_that_of_the_texts(ctest_t *test) {
    static const uint32_t three[FIVE] = {4, 1, 7};
    notice_texts texts;
    for (uint8_t said = 0; said <= UINT8_MAX - 1; said++) {
        uint32_t length = build((notice_raise){.title_bytes = 2, .choices = 3}, three);
        payload[offsetof(notice_raise, choices)] = said;
        CHECK_EQ_I64(test, reads(length, &texts), said == 3);
        if (said != 3) expect_nothing(test, &texts);
    }
}

static void t_a_choice_is_never_empty_and_always_ended(ctest_t *test) {
    static const uint32_t empty_one[FIVE] = {4, 0, 7};
    static const uint32_t good[FIVE] = {4, 1, 7};
    notice_texts texts;
    uint32_t length = build((notice_raise){.title_bytes = 2, .choices = 3}, empty_one);
    CHECK(test, !reads(length, &texts));
    length = build((notice_raise){.title_bytes = 2, .choices = 3}, good);
    CHECK(test, reads(length, &texts));
    payload[length - 1u] = 'x';
    CHECK(test, !reads(length, &texts));
}

static void t_nothing_behind_the_texts_is_read(ctest_t *test) {
    static const unsigned char whole[] = {'T', 'a', 'b', 'c'};
    const notice_raise raise = {.title_bytes = 1, .choices_bytes = 3, .choices = FIVE};
    const ev_bytes tail = {.bytes = whole, .len = sizeof whole};
    notice_texts texts;
    CHECK(test, !notice_texts_read(&raise, tail, &texts));
    expect_nothing(test, &texts);
}

static void t_sealed_texts_are_cut_like_plain_ones(ctest_t *test) {
    static const uint32_t eighty[FIVE] = {CHOICE, CHOICE, CHOICE, CHOICE, CHOICE};
    notice_raise raise = {.title_bytes = 136, .words_bytes = 520, .choices = FIVE, .text_seal = 1, .words_seal = 1, .text_person = 3};
    notice_texts texts;
    uint32_t length = build(raise, eighty);
    CHECK(test, stored(length));
    CHECK(test, reads(length, &texts));
    expect_part(test, &texts.title, 0, 136);
    expect_part(test, &texts.words, 136, 520);
    expect_part(test, &texts.choices[FIVE - 1], 136 + 520 + 4 * (CHOICE + 1), CHOICE);
    raise.words_seal = 0;
    CHECK(test, !reads(build(raise, eighty), &texts));
    expect_nothing(test, &texts);
    raise.words_bytes = 480;
    CHECK(test, reads(build(raise, eighty), &texts));
    expect_part(test, &texts.words, 136, 480);
    raise.text_seal = 0;
    CHECK(test, !reads(build(raise, eighty), &texts));
}

static void t_a_length_beyond_its_border_is_refused(ctest_t *test) {
    static const notice_raise wrong[] = {
        {.title_bytes = 0, .words_bytes = 5}, {.title_bytes = 97}, {.title_bytes = 1, .words_bytes = 481},
        {.title_bytes = UINT16_MAX, .words_bytes = UINT16_MAX, .choices_bytes = UINT16_MAX},
        {.title_bytes = 1, .choices_bytes = 406, .choices = 5}, {.title_bytes = 28, .text_seal = 1},
        {.title_bytes = 137, .text_seal = 1}, {.title_bytes = 1, .words_bytes = 28, .words_seal = 1},
        {.title_bytes = 1, .words_bytes = 521, .words_seal = 1}};
    notice_texts texts;
    memset(payload, 'x', sizeof payload);
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        ev_bytes tail = {.bytes = payload, .len = (uint32_t)wrong[index].title_bytes + wrong[index].words_bytes + wrong[index].choices_bytes};
        CHECK(test, !notice_texts_read(&wrong[index], tail, &texts));
        expect_nothing(test, &texts);
    }
}

CTEST_SUITE("notice_texts",
            {"an_entry_with_five_choices_of_eighty_bytes_fits", t_an_entry_with_five_choices_of_eighty_bytes_fits},
            {"one_byte_more_in_the_choices_is_refused", t_one_byte_more_in_the_choices_is_refused},
            {"six_choices_are_refused", t_six_choices_are_refused},
            {"an_entry_may_have_a_title_alone", t_an_entry_may_have_a_title_alone},
            {"the_number_of_choices_must_be_that_of_the_texts", t_the_number_of_choices_must_be_that_of_the_texts},
            {"a_choice_is_never_empty_and_always_ended", t_a_choice_is_never_empty_and_always_ended},
            {"nothing_behind_the_texts_is_read", t_nothing_behind_the_texts_is_read},
            {"sealed_texts_are_cut_like_plain_ones", t_sealed_texts_are_cut_like_plain_ones},
            {"a_length_beyond_its_border_is_refused", t_a_length_beyond_its_border_is_refused})
