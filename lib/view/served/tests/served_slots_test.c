#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/served/tests/kit.h"

static served_list shop(void) {
    kit_shop();
    (void)served_kit_build(SERVED_EVERY_SYSTEM, SERVED_EVERY_ACTION);
    return kit_list();
}

static bool same_pair(served_pair left, served_pair right) {
    return left.family == right.family && left.action == right.action;
}

static void t_a_place_in_the_list_is_its_row_in_the_table(ctest_t *test) {
    served_list list = shop();
    CHECK(test, same_pair(served_slots_of(&list, (served_pair){0, 1}), (served_pair){1, 2}));
    CHECK(test, same_pair(served_slots_of(&list, (served_pair){2, 0}), (served_pair){0, 1}));
    CHECK_EQ_U64(test, served_tool_slot(&list, 0, 1), 1);
    CHECK_EQ_U64(test, served_tool_slot(&list, 2, 0), 0);
}

static void t_a_place_past_the_list_has_no_row(ctest_t *test) {
    served_list list = shop();
    served_pair none = {SERVED_NO_SLOT, SERVED_NO_SLOT};
    CHECK(test, same_pair(served_slots_of(&list, (served_pair){3, 0}), none));
    CHECK(test, same_pair(served_slots_of(&list, (served_pair){0, 2}), (served_pair){1, SERVED_NO_SLOT}));
    CHECK_EQ_U64(test, served_tool_slot(&list, 3, 0), SERVED_NO_SLOT);
    CHECK_EQ_U64(test, served_tool_slot(&list, 1, 1), SERVED_NO_SLOT);
}

static void t_a_row_goes_back_to_its_place(ctest_t *test) {
    served_list list = shop();
    served_pair places = {0, 0};
    CHECK(test, served_places_of(&list, (served_pair){1, 2}, &places));
    CHECK(test, same_pair(places, (served_pair){0, 1}));
    CHECK(test, served_places_of(&list, (served_pair){2, 3}, &places));
    CHECK(test, same_pair(places, (served_pair){1, 0}));
}

static void t_a_row_that_is_not_listed_has_no_place(ctest_t *test) {
    served_list list = shop();
    served_pair places = {0, 0};
    CHECK(test, !served_places_of(&list, (served_pair){ENDPOINTS_FAMILIES_MAX, 0}, &places));
    CHECK(test, !served_places_of(&list, (served_pair){0, ENDPOINTS_ACTIONS_MAX}, &places));
    CHECK(test, !served_places_of(&list, (served_pair){0, 0}, &places));
    CHECK(test, !served_places_of(&list, (served_pair){3, 0}, &places));
    CHECK(test, served_kit_build(SERVED_EVERY_SYSTEM, 2));
    CHECK(test, served_places_of(&list, (served_pair){1, 0}, &places));
    CHECK(test, !served_places_of(&list, (served_pair){1, 2}, &places));
}

static void t_a_text_past_the_used_bytes_is_refused(ctest_t *test) {
    core_str_t text = {NULL, 0};
    uint32_t used = 0;
    kit_shop();
    used = kit_table()->texts.used;
    CHECK(test, served_text(kit_table(), (endpoints_text){used - 1u, 1}, &text));
    CHECK_EQ_U64(test, text.len, 1);
    CHECK(test, !served_text(kit_table(), (endpoints_text){used, 1}, &text));
    CHECK(test, !served_text(kit_table(), (endpoints_text){UINT32_MAX, UINT32_MAX}, &text));
}

CTEST_SUITE("served_slots", {"a_place_in_the_list_is_its_row_in_the_table", t_a_place_in_the_list_is_its_row_in_the_table},
            {"a_place_past_the_list_has_no_row", t_a_place_past_the_list_has_no_row},
            {"a_row_goes_back_to_its_place", t_a_row_goes_back_to_its_place},
            {"a_row_that_is_not_listed_has_no_place", t_a_row_that_is_not_listed_has_no_place},
            {"a_text_past_the_used_bytes_is_refused", t_a_text_past_the_used_bytes_is_refused})
