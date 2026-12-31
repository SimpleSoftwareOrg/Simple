#include <string.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/face_money_stage.h"
#include "ctest/ctest.h"

static face_day_kit *event_kit(const char *block, uint8_t flags, uint32_t width) {
    face_day_kit *kit = face_day_kit_begin(block);
    face_money_stage_begin();
    kit->has_money = true;
    kit->night = core_str_from_cstr("2027-01-16");
    kit->ask.wide = width;
    kit->ask.address = core_str_from_cstr("/night/2027-01-16");
    kit->person.flags = flags;
    return kit;
}

static void check_is_drawn(ctest_t *test, const char *block, const char *const says[2]) {
    for (uint32_t width = 0; width < DAY_KIT_WIDTHS; width++) {
        face_day_kit *kit = event_kit(block, MAY_IS_ACTIVE | MAY_IS_OWNER, face_day_kit_widths[width]);
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK(test, face_day_kit_says("\"drop\":[]"));
        for (size_t index = 0; index < 2; index++) {
            CHECK_EQ_STR(test, face_day_kit_says(says[index]) ? "" : says[index], "");
        }
    }
}

static void check_is_for_owners(ctest_t *test, const char *block, const char *title, const char *const says[2]) {
    face_day_kit *kit = event_kit(block, MAY_IS_ACTIVE, 390);
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_STR(test, face_day_kit_says(title) ? title : "", "");
    for (size_t index = 0; index < 2; index++) CHECK_EQ_STR(test, face_day_kit_says(says[index]) ? says[index] : "", "");
    CHECK_EQ_U64(test, face_money_stage_asked(), 0);
}

static void t_the_result_of_a_night_is_drawn_for_owners(ctest_t *test) {
    static const char *const says[2] = {"\"costs_cents\":", "Rent, goods and the other costs of the month are not taken off here."};
    check_is_drawn(test, "night_result", says);
    check_is_for_owners(test, "night_result", "\"Result\"", says);
}

static void t_what_came_in_is_drawn_for_owners(ctest_t *test) {
    static const char *const says[2] = {"\"bar_cents\":290500,", "No income is known for this night."};
    check_is_drawn(test, "night_income", says);
    check_is_for_owners(test, "night_income", "\"Bar, door and tips\"", says);
}

static void t_the_form_for_the_income_is_drawn(ctest_t *test) {
    static const char *const says[2] = {"Only for nights without receipts from the till.", "Save the income"};
    check_is_drawn(test, "night_set_income", says);
}

static void t_the_form_for_a_cost_is_drawn_for_owners(ctest_t *test) {
    static const char *const says[2] = {"Leave it empty when you do not know.", "Save the cost"};
    check_is_drawn(test, "night_set_cost", says);
    check_is_for_owners(test, "night_set_cost", "\"Change a cost\"", says);
}

static void t_the_form_for_free_entrances_is_drawn(ctest_t *test) {
    static const char *const says[2] = {"Everybody who came in without a ticket this night. 0 takes it back.", "Save the free entrances"};
    check_is_drawn(test, "night_set_free", says);
}

CTEST_SUITE("face_event_blocks",
            {"the_result_of_a_night_is_drawn_for_owners", t_the_result_of_a_night_is_drawn_for_owners},
            {"what_came_in_is_drawn_for_owners", t_what_came_in_is_drawn_for_owners},
            {"the_form_for_the_income_is_drawn", t_the_form_for_the_income_is_drawn},
            {"the_form_for_a_cost_is_drawn_for_owners", t_the_form_for_a_cost_is_drawn_for_owners},
            {"the_form_for_free_entrances_is_drawn", t_the_form_for_free_entrances_is_drawn})
