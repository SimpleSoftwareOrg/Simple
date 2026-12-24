#include "ctest/ctest.h"
#include "lib/edge/usemark/tests/usemark_kit.h"

static const usemark_line checked = {.checked_day = 20811, .word = USEMARK_ON, .reference = {[USEMARK_REFERENCE_BYTES - 1] = 1}};

static void gives(ctest_t *test, const usemark_settings *settings, uint8_t person_class, usemark_switch expected) {
    usemark_switch given = usemark_switch_of(settings, person_class);
    CHECK(test, given.word == expected.word);
    CHECK(test, given.why == expected.why);
}

static void guest_gives(ctest_t *test, const usemark_line *guest, usemark_switch expected) {
    usemark_settings settings = {.guest = *guest};
    gives(test, &settings, USEMARK_GUEST, expected);
}

static void t_nothing_set(ctest_t *test) {
    usemark_settings settings = {0};
    gives(test, &settings, USEMARK_STAFF, (usemark_switch){USEMARK_OFF, USEMARK_AS_SET});
    gives(test, &settings, USEMARK_GUEST, (usemark_switch){USEMARK_OFF, USEMARK_AS_SET});
}

static void t_unknown_class(ctest_t *test) {
    usemark_settings settings = {.staff = checked, .guest = checked};
    gives(test, &settings, 0, (usemark_switch){USEMARK_OFF, USEMARK_UNKNOWN_CLASS});
    gives(test, &settings, 3, (usemark_switch){USEMARK_OFF, USEMARK_UNKNOWN_CLASS});
    gives(test, &settings, UINT8_MAX, (usemark_switch){USEMARK_OFF, USEMARK_UNKNOWN_CLASS});
}

static void t_words_of_each_class(ctest_t *test) {
    for (uint32_t word = 0; word <= UINT8_MAX; word++) {
        usemark_switch as_set = {word & UINT8_MAX, USEMARK_AS_SET};
        usemark_switch unknown = {USEMARK_OFF, USEMARK_UNKNOWN_WORD};
        usemark_switch expected = word <= USEMARK_ON ? as_set : unknown;
        usemark_settings staff = {.staff = {.word = as_set.word}};
        usemark_line guest = checked;
        guest.word = as_set.word;
        gives(test, &staff, USEMARK_STAFF, expected);
        gives(test, &staff, USEMARK_GUEST, (usemark_switch){USEMARK_OFF, USEMARK_AS_SET});
        guest_gives(test, &guest, expected);
    }
}

static void t_guests_without_the_check(ctest_t *test) {
    usemark_switch unchecked = {USEMARK_OFF, USEMARK_NO_LEGAL_CHECK};
    usemark_line no_day = checked;
    usemark_line late_day = checked;
    usemark_line no_reference = {.checked_day = checked.checked_day, .word = USEMARK_ON};
    usemark_line ask = {.word = USEMARK_ASK};
    usemark_line off = {.word = USEMARK_OFF};
    no_day.checked_day = 0;
    late_day.checked_day = USEMARK_DAY_LAST + 1;
    guest_gives(test, &no_day, unchecked);
    guest_gives(test, &late_day, unchecked);
    guest_gives(test, &no_reference, unchecked);
    guest_gives(test, &ask, unchecked);
    guest_gives(test, &off, (usemark_switch){USEMARK_OFF, USEMARK_AS_SET});
    late_day.checked_day = USEMARK_DAY_LAST;
    guest_gives(test, &late_day, (usemark_switch){USEMARK_ON, USEMARK_AS_SET});
}

CTEST_SUITE("usemark_switch", {"a_missing_line_is_off", t_nothing_set}, {"an_unknown_class_is_off", t_unknown_class},
            {"each_class_has_the_word_of_its_own_line", t_words_of_each_class},
            {"guests_without_date_and_reference_are_off_and_it_says_so", t_guests_without_the_check})
