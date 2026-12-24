#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/usemark/tests/usemark_kit.h"

enum { GUARD_BYTES = 8, GUARD = 0xC3 };

static void refused(ctest_t *test, const uint8_t *key, const usemark_wish *wish, usemark_answer why) {
    char text[USEMARK_TICKET_SIGNS + GUARD_BYTES];
    memset(text, GUARD, sizeof text);
    CHECK(test, usemark_ticket(key, wish, text) == why);
    CHECK(test, usemark_kit_all_bytes(text, USEMARK_TICKET_SIGNS, 0));
    CHECK(test, usemark_kit_all_bytes(text + USEMARK_TICKET_SIGNS, GUARD_BYTES, GUARD));
}

static void t_fields_come_back(ctest_t *test) {
    usemark_wish wish = {.person = 1, .application = 0xA1B2C3D4, .day = 0xE5F60718, .build = 0x293A4B5C,
                         .person_class = USEMARK_GUEST, .role = 0xFE, .sort = USEMARK_USE, .word = USEMARK_ON};
    usemark_kit_paper paper;
    usemark_fields fields;
    CHECK(test, usemark_kit_made(usemark_kit_key, &wish, &paper));
    CHECK(test, usemark_kit_read(usemark_kit_key, &paper, &fields) == USEMARK_OK);
    CHECK(test, fields.application == wish.application);
    CHECK(test, fields.day == wish.day);
    CHECK(test, fields.build == wish.build);
    CHECK(test, fields.person_class == wish.person_class);
    CHECK(test, fields.role == wish.role);
    CHECK(test, fields.sort == wish.sort);
    CHECK(test, fields.spare == 0);
}

static void t_taps_without_a_mark(ctest_t *test) {
    usemark_wish taps = usemark_kit_wish_for_taps();
    usemark_wish use = usemark_kit_wish();
    usemark_kit_paper paper;
    usemark_fields fields;
    CHECK(test, usemark_kit_made(usemark_kit_key, &taps, &paper));
    CHECK(test, usemark_kit_read(usemark_kit_key, &paper, &fields) == USEMARK_OK);
    CHECK(test, fields.sort == USEMARK_TAPS);
    CHECK(test, usemark_kit_all_bytes(fields.mark, sizeof fields.mark, 0));
    CHECK(test, usemark_kit_made(usemark_kit_key, &use, &paper));
    CHECK(test, usemark_kit_read(usemark_kit_key, &paper, &fields) == USEMARK_OK);
    CHECK(test, !usemark_kit_all_bytes(fields.mark, sizeof fields.mark, 0));
}

static void t_taps_of_two_persons(ctest_t *test) {
    usemark_wish first = usemark_kit_wish_for_taps();
    usemark_wish second = first;
    usemark_kit_paper left;
    usemark_kit_paper right;
    second.person++;
    CHECK(test, usemark_kit_made(usemark_kit_key, &first, &left));
    CHECK(test, usemark_kit_made(usemark_kit_key, &second, &right));
    CHECK(test, memcmp(left.text, right.text, sizeof left.text) == 0);
}

static void t_only_on(ctest_t *test) {
    usemark_wish use = usemark_kit_wish();
    usemark_wish taps = usemark_kit_wish_for_taps();
    usemark_kit_paper paper;
    for (uint32_t word = 0; word <= UINT8_MAX; word++) {
        use.word = word & UINT8_MAX;
        taps.word = use.word;
        if (word == USEMARK_ON) continue;
        refused(test, usemark_kit_key, &use, USEMARK_NOT_ON);
        refused(test, usemark_kit_key, &taps, USEMARK_NOT_ON);
    }
    use.word = USEMARK_ON;
    CHECK(test, usemark_kit_made(usemark_kit_key, &use, &paper));
}

static void t_unknown_fields(ctest_t *test) {
    static const uint8_t unknown[] = {0, 3, UINT8_MAX};
    usemark_wish nobody = usemark_kit_wish();
    usemark_wish nobody_taps = usemark_kit_wish_for_taps();
    nobody.person = 0;
    nobody_taps.person = 0;
    refused(test, usemark_kit_key, &nobody, USEMARK_BAD_FIELD);
    refused(test, usemark_kit_key, &nobody_taps, USEMARK_BAD_FIELD);
    for (size_t index = 0; index < sizeof unknown; index++) {
        usemark_wish odd_class = usemark_kit_wish();
        usemark_wish odd_sort = usemark_kit_wish();
        odd_class.person_class = unknown[index];
        odd_sort.sort = unknown[index];
        refused(test, usemark_kit_key, &odd_class, USEMARK_BAD_FIELD);
        refused(test, usemark_kit_key, &odd_sort, USEMARK_BAD_FIELD);
    }
}

static void t_without_a_key(ctest_t *test) {
    usemark_wish use = usemark_kit_wish();
    usemark_wish taps = usemark_kit_wish_for_taps();
    usemark_kit_paper paper;
    uint8_t nearly[USEMARK_KEY_BYTES] = {0};
    refused(test, usemark_kit_zero_key, &use, USEMARK_NO_KEY);
    refused(test, usemark_kit_zero_key, &taps, USEMARK_NO_KEY);
    nearly[USEMARK_KEY_BYTES - 1] = 1;
    CHECK(test, usemark_kit_made(nearly, &use, &paper));
}

CTEST_SUITE("usemark_ticket", {"what_goes_in_comes_out", t_fields_come_back},
            {"a_ticket_for_taps_has_no_mark", t_taps_without_a_mark},
            {"tickets_for_taps_do_not_tell_two_persons_apart", t_taps_of_two_persons},
            {"only_the_word_on_makes_a_ticket", t_only_on},
            {"nobody_and_unknown_classes_and_sorts_get_no_ticket", t_unknown_fields},
            {"a_key_of_zeros_makes_no_ticket", t_without_a_key})
