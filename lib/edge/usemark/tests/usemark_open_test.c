#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/usemark/tests/usemark_kit.h"

enum { CLASS_PLACE = 1, SORT_PLACE = 3, MARK_PLACE = 12, BYTE_BITS = 8, CASE_BIT = 0x20 };

static void stays_shut(ctest_t *test, const uint8_t *key, const usemark_kit_paper *paper, usemark_answer why) {
    usemark_fields fields;
    CHECK(test, usemark_kit_read(key, paper, &fields) == why);
    CHECK(test, usemark_kit_all_bytes(&fields, sizeof fields, 0));
}

static void each_bit_turned(ctest_t *test, const usemark_wish *wish) {
    usemark_kit_paper paper;
    CHECK(test, usemark_kit_made(usemark_kit_key, wish, &paper));
    for (uint32_t bit = 0; bit < USEMARK_TICKET_BYTES * BYTE_BITS; bit++) {
        usemark_kit_paper changed = paper;
        changed.bytes[bit / BYTE_BITS] ^= (1u << (bit % BYTE_BITS)) & UINT8_MAX;
        usemark_kit_write(&changed);
        stays_shut(test, usemark_kit_key, &changed, USEMARK_BAD_SEAL);
    }
}

static void t_changed_ticket(ctest_t *test) {
    usemark_wish use = usemark_kit_wish();
    usemark_wish taps = usemark_kit_wish_for_taps();
    each_bit_turned(test, &use);
    each_bit_turned(test, &taps);
}

static void t_other_keys(ctest_t *test) {
    usemark_wish wish = usemark_kit_wish();
    usemark_kit_paper paper;
    CHECK(test, usemark_kit_made(usemark_kit_key, &wish, &paper));
    stays_shut(test, usemark_kit_next_key, &paper, USEMARK_BAD_SEAL);
}

static void t_key_of_zeros(ctest_t *test) {
    usemark_wish wish = usemark_kit_wish_for_taps();
    usemark_kit_paper paper;
    CHECK(test, usemark_kit_made(usemark_kit_key, &wish, &paper));
    CHECK(test, usemark_kit_seal(usemark_kit_zero_key, &paper));
    stays_shut(test, usemark_kit_zero_key, &paper, USEMARK_NO_KEY);
}

static void t_length(ctest_t *test) {
    usemark_wish wish = usemark_kit_wish();
    usemark_kit_paper paper;
    usemark_fields fields;
    char longer[USEMARK_TICKET_SIGNS + 1];
    CHECK(test, usemark_kit_made(usemark_kit_key, &wish, &paper));
    memcpy(longer, paper.text, sizeof paper.text);
    longer[USEMARK_TICKET_SIGNS] = '0';
    CHECK(test, usemark_open(usemark_kit_key, (core_str_t){longer, USEMARK_TICKET_SIGNS}, &fields) == USEMARK_OK);
    CHECK(test, usemark_open(usemark_kit_key, (core_str_t){longer, sizeof longer}, &fields) == USEMARK_BAD_SHAPE);
    CHECK(test, usemark_open(usemark_kit_key, (core_str_t){longer, USEMARK_TICKET_SIGNS - 1}, &fields) == USEMARK_BAD_SHAPE);
    CHECK(test, usemark_open(usemark_kit_key, (core_str_t){NULL, 0}, &fields) == USEMARK_BAD_SHAPE);
}

static void t_signs(ctest_t *test) {
    static const char odd[] = {'g', '/', ':', '`', ' ', '\0', '\n'};
    usemark_wish wish = usemark_kit_wish();
    usemark_kit_paper paper;
    CHECK(test, usemark_kit_made(usemark_kit_key, &wish, &paper));
    for (size_t place = 0; place < sizeof paper.text; place++) {
        for (size_t index = 0; index < sizeof odd; index++) {
            usemark_kit_paper changed = paper;
            changed.text[place] = odd[index];
            stays_shut(test, usemark_kit_key, &changed, USEMARK_BAD_SHAPE);
        }
    }
}

static void t_capital_letters(ctest_t *test) {
    usemark_wish wish = usemark_kit_wish();
    usemark_kit_paper paper;
    size_t letters = 0;
    CHECK(test, usemark_kit_made(usemark_kit_key, &wish, &paper));
    for (size_t place = 0; place < sizeof paper.text; place++) {
        usemark_kit_paper changed = paper;
        if (paper.text[place] < 'a') continue;
        changed.text[place] ^= CASE_BIT;
        stays_shut(test, usemark_kit_key, &changed, USEMARK_BAD_SHAPE);
        letters++;
    }
    CHECK(test, letters > 0);
}

static void resealed(ctest_t *test, const usemark_wish *wish, size_t place, uint8_t value) {
    usemark_kit_paper paper;
    CHECK(test, usemark_kit_made(usemark_kit_key, wish, &paper));
    paper.bytes[place] = value;
    CHECK(test, usemark_kit_seal(usemark_kit_key, &paper));
    stays_shut(test, usemark_kit_key, &paper, USEMARK_BAD_FIELD);
}

static void t_sealed_but_unknown(ctest_t *test) {
    static const uint8_t unknown[] = {0, 3, UINT8_MAX};
    usemark_wish use = usemark_kit_wish();
    for (size_t index = 0; index < sizeof unknown; index++) {
        resealed(test, &use, 0, unknown[index]);
        resealed(test, &use, CLASS_PLACE, unknown[index]);
        resealed(test, &use, SORT_PLACE, unknown[index]);
    }
}

static void t_unknown_sort_without_a_mark(ctest_t *test) {
    static const uint8_t unknown[] = {0, 3, UINT8_MAX};
    usemark_wish taps = usemark_kit_wish_for_taps();
    for (size_t index = 0; index < sizeof unknown; index++) resealed(test, &taps, SORT_PLACE, unknown[index]);
}

static void t_sealed_taps_with_a_mark(ctest_t *test) {
    usemark_wish taps = usemark_kit_wish_for_taps();
    for (size_t place = 0; place < USEMARK_MARK_BYTES; place++) resealed(test, &taps, MARK_PLACE + place, 1);
}

CTEST_SUITE("usemark_open", {"r14_a_changed_ticket_does_not_open", t_changed_ticket},
            {"a_ticket_opens_only_with_its_own_key", t_other_keys}, {"a_key_of_zeros_opens_nothing", t_key_of_zeros},
            {"a_ticket_has_exactly_80_signs", t_length}, {"other_signs_do_not_open", t_signs},
            {"capital_letters_do_not_open", t_capital_letters},
            {"sealed_but_unknown_fields_do_not_open", t_sealed_but_unknown},
            {"an_unknown_sort_with_a_mark_of_zeros_does_not_open", t_unknown_sort_without_a_mark},
            {"sealed_taps_with_a_mark_do_not_open", t_sealed_taps_with_a_mark})
