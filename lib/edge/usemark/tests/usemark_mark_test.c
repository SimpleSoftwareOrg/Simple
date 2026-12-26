#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/usemark/tests/usemark_kit.h"

typedef struct mark_of_wish {
    uint8_t bytes[USEMARK_MARK_BYTES];
} mark_of_wish;

static mark_of_wish mark_with(ctest_t *test, const uint8_t *key, const usemark_wish *wish) {
    usemark_kit_paper paper;
    usemark_fields fields;
    mark_of_wish mark;
    CHECK(test, usemark_kit_made(key, wish, &paper));
    CHECK(test, usemark_kit_read(key, &paper, &fields) == USEMARK_OK);
    memcpy(mark.bytes, fields.mark, sizeof mark.bytes);
    return mark;
}

static bool same(mark_of_wish left, mark_of_wish right) { return memcmp(left.bytes, right.bytes, sizeof left.bytes) == 0; }

static void t_two_days(ctest_t *test) {
    usemark_wish today = usemark_kit_wish();
    usemark_wish tomorrow = today;
    mark_of_wish mark = mark_with(test, usemark_kit_key, &today);
    tomorrow.day++;
    CHECK(test, !same(mark, mark_with(test, usemark_kit_next_key, &tomorrow)));
    CHECK(test, !same(mark, mark_with(test, usemark_kit_next_key, &today)));
    CHECK(test, !same(mark, mark_with(test, usemark_kit_key, &tomorrow)));
}

static void t_two_applications(ctest_t *test) {
    usemark_wish first = usemark_kit_wish();
    usemark_wish second = first;
    second.application++;
    CHECK(test, !same(mark_with(test, usemark_kit_key, &first), mark_with(test, usemark_kit_key, &second)));
}

static void t_two_persons(ctest_t *test) {
    usemark_wish first = usemark_kit_wish();
    mark_of_wish mark = mark_with(test, usemark_kit_key, &first);
    for (uint32_t bit = 0; bit < 32u; bit++) {
        usemark_wish second = first;
        second.person ^= 1u << bit;
        CHECK(test, !same(mark, mark_with(test, usemark_kit_key, &second)));
    }
}

static void t_two_classes(ctest_t *test) {
    usemark_wish staff = usemark_kit_wish();
    usemark_wish guest = staff;
    guest.person_class = USEMARK_GUEST;
    CHECK(test, !same(mark_with(test, usemark_kit_key, &staff), mark_with(test, usemark_kit_key, &guest)));
}

static void t_one_person_counts_once(ctest_t *test) {
    usemark_wish morning = usemark_kit_wish();
    usemark_wish evening = morning;
    evening.role++;
    evening.build++;
    CHECK(test, same(mark_with(test, usemark_kit_key, &morning), mark_with(test, usemark_kit_key, &evening)));
}

CTEST_SUITE("usemark_mark", {"r12_two_days_two_marks", t_two_days}, {"r12_two_applications_two_marks", t_two_applications},
            {"two_persons_have_two_marks", t_two_persons}, {"staff_7_is_not_guest_7", t_two_classes},
            {"one_person_has_one_mark_all_day", t_one_person_counts_once})
