#include <string.h>

#include "ctest/ctest.h"
#include "tools/measure/parts/tests/measureparts_kit.h"

static char name_bytes[MEASUREPARTS_FOLDER_MOST + 2];

static const char *repeat_letter(size_t count) {
    memset(name_bytes, 'a', count);
    name_bytes[count] = '\0';
    return name_bytes;
}

static void check_line(ctest_t *test, measureparts_list *list, const char *line) {
    measureparts_answer answer = measureparts_kit_screens(list, "apps/one", line);
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_GOOD);
}

static void the_number_is_the_known_one(ctest_t *test) {
    CHECK_EQ_U64(test, measureparts_number(core_str_from_cstr("")), 0x811c9dc5u);
    CHECK_EQ_U64(test, measureparts_number(core_str_from_cstr("a")), 0xe40c292cu);
    CHECK_EQ_U64(test, measureparts_number(core_str_from_cstr("foobar")), 0xbf9cf968u);
    CHECK_EQ_U64(test, measureparts_number(core_str_from_cstr("counts")), 0x59ffbb85u);
    CHECK_EQ_U64(test, measureparts_number(core_str_from_cstr("plus")), 0xc4adc675u);
    CHECK_EQ_U64(test, measureparts_number(core_str_from_cstr(repeat_letter(48))), 0x9e51a975u);
}

static void an_identifier_with_a_number_is_refused(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", "row7", "Text"));
    CHECK_EQ_STR(test, measureparts_kit_refused(list), "refused\tdoor\trow7\t\ta name has a digit\n");
    CHECK_EQ_STR(test, measureparts_kit_written(list), "false");
    list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door7", "plus", "Text"));
    CHECK_EQ_STR(test, measureparts_kit_refused(list), "refused\tdoor7\tplus\t\ta name has a digit\n");
    CHECK_EQ_STR(test, measureparts_kit_written(list), "false");
    list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", "\\u0037x", "Text"));
    CHECK_EQ_STR(test, measureparts_kit_refused(list), "refused\tdoor\t7x\t\ta name has a digit\n");
    CHECK_EQ_STR(test, measureparts_kit_written(list), "false");
}

static void the_first_and_the_last_digit_are_refused(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", "row0", "Text"));
    CHECK_EQ_STR(test, measureparts_kit_refused(list), "refused\tdoor\trow0\t\ta name has a digit\n");
    CHECK_EQ_STR(test, measureparts_kit_written(list), "false");
    list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", "row9", "Text"));
    CHECK_EQ_STR(test, measureparts_kit_refused(list), "refused\tdoor\trow9\t\ta name has a digit\n");
    CHECK_EQ_STR(test, measureparts_kit_written(list), "false");
}

static void two_names_with_one_number_are_refused(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("list_move_send", "plus", "Text"));
    check_line(test, list, measureparts_kit_line("row_icon_shift", "plus", "Text"));
    CHECK_EQ_STR(test, measureparts_kit_refused(list),
                 "refused\trow_icon_shift\tplus\tlist_move_send\ttwo screens have one number\n");
    CHECK_EQ_STR(test, measureparts_kit_written(list), "false");
    list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", "edit_move_show", "Text"));
    check_line(test, list, measureparts_kit_line("door", "clear_copy_line", "Text"));
    CHECK_EQ_STR(test, measureparts_kit_refused(list),
                 "refused\tdoor\tclear_copy_line\tedit_move_show\ttwo elements have one number\n");
    CHECK_EQ_STR(test, measureparts_kit_written(list), "false");
}

static void one_number_in_two_screens_is_fine(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", "edit_move_show", "Text"));
    check_line(test, list, measureparts_kit_line("shop", "clear_copy_line", "Text"));
    CHECK_EQ_U64(test, list->refusal_count, 0);
    CHECK_EQ_U64(test, list->row_count, 2);
}

static void the_length_has_a_border(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", repeat_letter(48), "Text"));
    CHECK_EQ_U64(test, list->refusal_count, 0);
    check_line(test, list, measureparts_kit_line("door", repeat_letter(49), "Text"));
    CHECK_EQ_U64(test, list->refusal_count, 1);
    CHECK(test, strstr(measureparts_kit_refused(list), "a name is longer than 48 signs\n") != NULL);
    CHECK(test, strstr(measureparts_kit_refused(list), repeat_letter(48)) != NULL);
    list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", "", "Text"));
    CHECK_EQ_STR(test, measureparts_kit_refused(list), "refused\tdoor\t\t\ta name is empty\n");
}

static void a_strange_sign_is_refused_and_not_shown(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", "a b", "Text"));
    check_line(test, list, measureparts_kit_line("door", "a\\u0009b", "Text"));
    check_line(test, list, measureparts_kit_line("door", "caf\\u00e9", "Text"));
    CHECK_EQ_U64(test, list->refusal_count, 2);
    CHECK_EQ_STR(test, measureparts_kit_refused(list),
                 "refused\tdoor\ta?b\t\ta name has a blank or a sign outside of ASCII\n"
                 "refused\tdoor\tcaf??\t\ta name has a blank or a sign outside of ASCII\n");
}

static void every_refusal_is_named_once(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    char element[4] = {'a', 'a', '7', '\0'};
    const char *refused;
    check_line(test, list, measureparts_kit_line("door", "row7", "Text"));
    check_line(test, list, measureparts_kit_line("door", "row7", "Text"));
    check_line(test, list, measureparts_kit_line("door", "row7", "Text"));
    CHECK_EQ_U64(test, list->refusal_count, 1);
    for (uint32_t index = 0; index < 32; index++) {
        element[0] = (char)('a' + index / 26);
        element[1] = (char)('a' + index % 26);
        check_line(test, list, measureparts_kit_line("door", element, "Text"));
    }
    CHECK_EQ_U64(test, list->refusal_count, MEASUREPARTS_REFUSALS);
    CHECK(test, list->more_refusals);
    refused = measureparts_kit_refused(list);
    CHECK(test, strstr(refused, "and more\n") != NULL);
}

static void one_element_with_two_types_is_refused(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", "plus", "Button"));
    check_line(test, list, measureparts_kit_line("door", "plus", "Text"));
    CHECK_EQ_STR(test, measureparts_kit_refused(list), "refused\tdoor\tplus\tButton\tone element has two types\n");
    list = measureparts_kit_list(0);
    check_line(test, list, measureparts_kit_line("door", "plus", "Text"));
    check_line(test, list, measureparts_kit_line("door", "plus", "Button"));
    CHECK_EQ_STR(test, measureparts_kit_refused(list), "refused\tdoor\tplus\tText\tone element has two types\n");
}

static void one_screen_in_two_folders_is_refused(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    const char *line = measureparts_kit_line("door", "plus", "Text");
    CHECK_EQ_U64(test, measureparts_kit_screens(list, "apps/one", line).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_U64(test, measureparts_kit_screens(list, "apps/two", line).fault, MEASUREPARTS_GOOD);
    CHECK_EQ_STR(test, measureparts_kit_refused(list), "refused\tdoor\tplus\tapps/one\tone screen has two folders\n");
}

static void a_folder_is_a_path_inside(ctest_t *test) {
    static const char *const bad[] = {"", "/a", "a/", "a//b", ".", "..", "a/../b", "a b"};
    static const char *const good[] = {"a", "apps/one.two", "v2/x", "..."};
    measureparts_list *list = measureparts_kit_list(0);
    measureparts_answer answer;
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        answer = measureparts_kit_screens(list, bad[index], "{}");
        CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_E_FOLDER);
        CHECK_EQ_U64(test, answer.line, 0);
    }
    answer = measureparts_kit_screens(list, repeat_letter(128), "{}");
    CHECK_EQ_U64(test, answer.fault, MEASUREPARTS_E_FOLDER);
    CHECK_EQ_U64(test, answer.line, 0);
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        CHECK_EQ_U64(test, measureparts_kit_screens(list, good[index], "{}").fault, MEASUREPARTS_GOOD);
    }
    CHECK_EQ_U64(test, measureparts_kit_screens(list, repeat_letter(127), "{}").fault, MEASUREPARTS_GOOD);
}

static void fill_screen_name(char *name, uint32_t index) {
    name[0] = 's';
    name[1] = (char)('a' + (index / 676u) % 26u);
    name[2] = (char)('a' + (index / 26u) % 26u);
    name[3] = (char)('a' + index % 26u);
    name[4] = '\0';
}

static void fill_element_name(char *name, uint32_t index) {
    name[0] = (char)('a' + (index >> 12) % 16u);
    name[1] = (char)('a' + (index >> 8) % 16u);
    name[2] = (char)('a' + (index >> 4) % 16u);
    name[3] = (char)('a' + index % 16u);
    name[4] = '\0';
}

static void the_list_has_room_for_so_many(ctest_t *test) {
    measureparts_list *list = measureparts_kit_list(0);
    char name[5];
    for (uint32_t index = 0; index < MEASUREPARTS_SCREENS; index++) {
        fill_screen_name(name, index);
        check_line(test, list, measureparts_kit_line(name, "plus", "Text"));
    }
    CHECK_EQ_U64(test, list->refusal_count, 0);
    fill_screen_name(name, MEASUREPARTS_SCREENS);
    CHECK_EQ_U64(test, measureparts_kit_screens(list, "apps/one", measureparts_kit_line(name, "plus", "Text")).fault, MEASUREPARTS_E_ROOM);
    list = measureparts_kit_list(0);
    for (uint32_t index = 0; index < MEASUREPARTS_ELEMENTS; index++) {
        fill_element_name(name, index);
        check_line(test, list, measureparts_kit_line("door", name, "Text"));
    }
    CHECK_EQ_U64(test, list->refusal_count, 0);
    fill_element_name(name, MEASUREPARTS_ELEMENTS);
    CHECK_EQ_U64(test, measureparts_kit_screens(list, "apps/one", measureparts_kit_line("door", name, "Text")).fault, MEASUREPARTS_E_ROOM);
}

CTEST_SUITE("measureparts_names",
            {"the_number_is_the_known_one", the_number_is_the_known_one},
            {"an_identifier_with_a_number_is_refused", an_identifier_with_a_number_is_refused},
            {"the_first_and_the_last_digit_are_refused", the_first_and_the_last_digit_are_refused},
            {"two_names_with_one_number_are_refused", two_names_with_one_number_are_refused},
            {"one_number_in_two_screens_is_fine", one_number_in_two_screens_is_fine},
            {"the_length_has_a_border", the_length_has_a_border},
            {"a_strange_sign_is_refused_and_not_shown", a_strange_sign_is_refused_and_not_shown},
            {"every_refusal_is_named_once", every_refusal_is_named_once},
            {"one_element_with_two_types_is_refused", one_element_with_two_types_is_refused},
            {"one_screen_in_two_folders_is_refused", one_screen_in_two_folders_is_refused},
            {"a_folder_is_a_path_inside", a_folder_is_a_path_inside},
            {"the_list_has_room_for_so_many", the_list_has_room_for_so_many})
