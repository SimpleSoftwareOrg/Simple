#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/useline/useline.h"
#include "lib/fmt/useline/useline_good.h"
#include "lib/fmt/useline/useline_names.h"

enum { LIST_TEST_TEXT = 1048576 };

static char list_test_text[LIST_TEST_TEXT];
static char list_test_name[64];
static char list_test_folder[USELINE_FOLDER_MOST + 4];
static core_buf_t list_test_buf;
static useline_list list_test_list;
static useline_list list_test_zero;
static useline_line list_test_record;

static bool useline_list_test_next_line(core_str_t *rest, core_str_t *line) {
    if (rest->len == 0) return false;
    (void)core_str_split_once(*rest, core_str_from_cstr("\n"), line, rest);
    return true;
}

static core_str_t useline_list_test_good_line(uint32_t wanted) {
    core_str_t rest = core_str_from_cstr((const char *)useline_good);
    core_str_t line = {NULL, 0};
    for (uint32_t number = 1; useline_list_test_next_line(&rest, &line); number++) {
        if (number == wanted) return line;
    }
    return (core_str_t){NULL, 0};
}

static void useline_list_test_put_hex(uint32_t number) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t left = 8; left > 0; left--) {
        core_buf_put_char(&list_test_buf, digits[(number >> (4u * (left - 1u))) & 15u]);
    }
}

static void useline_list_test_start(void) {
    (void)core_buf_init(&list_test_buf, list_test_text, sizeof list_test_text);
    core_buf_put_str(&list_test_buf, core_str_from_cstr("names 1\n"));
}

static void add_row(const char *screen, const char *element) {
    core_str_t screen_str = core_str_from_cstr(screen);
    core_str_t element_str = core_str_from_cstr(element);
    core_buf_put_str(&list_test_buf, screen_str);
    core_buf_put_char(&list_test_buf, '\t');
    useline_list_test_put_hex(useline_number(screen_str));
    core_buf_put_char(&list_test_buf, '\t');
    core_buf_put_str(&list_test_buf, element_str);
    core_buf_put_char(&list_test_buf, '\t');
    useline_list_test_put_hex(useline_number(element_str));
    core_buf_put_str(&list_test_buf, core_str_from_cstr("\tButton\tyes\tsystems/demo_tally\n"));
}

static void useline_list_test_expect_fault(ctest_t *test, core_str_t text, useline_list_fault fault, uint32_t line) {
    memset(&list_test_list, 0x5A, sizeof list_test_list);
    useline_list_answer answer = useline_list_read(&list_test_list, text);
    CHECK_EQ_I64(test, answer.fault, fault);
    CHECK_EQ_U64(test, answer.line, line);
    CHECK(test, memcmp(&list_test_list, &list_test_zero, sizeof list_test_list) == 0);
}

static void useline_list_test_replace_once(const char *old_text, const char *new_text) {
    core_str_t source = core_str_from_cstr((const char *)useline_example_names);
    core_str_t head = {NULL, 0};
    core_str_t tail = {NULL, 0};
    (void)core_str_split_once(source, core_str_from_cstr(old_text), &head, &tail);
    (void)core_buf_init(&list_test_buf, list_test_text, sizeof list_test_text);
    core_buf_put_str(&list_test_buf, head);
    core_buf_put_str(&list_test_buf, core_str_from_cstr(new_text));
    core_buf_put_str(&list_test_buf, tail);
}

static void useline_list_test_check_pair(ctest_t *test, const char *screen, const char *element, uint32_t others) {
    useline_names found = useline_look(&list_test_list, &list_test_record);
    CHECK(test, core_str_eq(found.screen, core_str_from_cstr(screen)));
    CHECK(test, core_str_eq(found.element, core_str_from_cstr(element)));
    CHECK_EQ_U64(test, found.others, others);
}

static void useline_list_test_check_kind(ctest_t *test, uint32_t good_index) {
    uint32_t counts = useline_number(core_str_from_cstr("counts"));
    uint32_t door = useline_number(core_str_from_cstr("door"));
    uint32_t plus = useline_number(core_str_from_cstr("plus"));
    uint32_t note = useline_number(core_str_from_cstr("note"));
    uint32_t marker_sum = useline_number(core_str_from_cstr("marker_sum"));
    uint32_t marker_name = useline_number(core_str_from_cstr("marker_name"));
    CHECK_EQ_I64(test, useline_read(useline_list_test_good_line(good_index), &list_test_record), USELINE_GOOD);
    list_test_record.screen = counts;
    list_test_record.element = plus;
    useline_list_test_check_pair(test, "counts", "plus", 0);
    list_test_record.element = USELINE_NONE;
    useline_list_test_check_pair(test, "counts", "", 0);
    list_test_record.screen = door;
    list_test_record.element = note;
    useline_list_test_check_pair(test, "door", "other", 1);
    list_test_record.screen = counts;
    list_test_record.element = marker_sum;
    useline_list_test_check_pair(test, "counts", "other", 1);
    list_test_record.screen = marker_name;
    list_test_record.element = plus;
    useline_list_test_check_pair(test, "other", "other", 2);
    list_test_record.element = USELINE_NONE;
    useline_list_test_check_pair(test, "other", "", 1);
}

static void t_the_numbers_are_those_of_the_client(ctest_t *test) {
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("")), 0x811c9dc5u);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("a")), 0xe40c292cu);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("foobar")), 0xbf9cf968u);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("counts")), 0x59ffbb85u);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("door")), 0x21f5b729u);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("plus")), 0xc4adc675u);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("note")), 0x919a0c3du);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("total")), 0x04d092fdu);
}

static void t_the_example_list_is_read(ctest_t *test) {
    useline_list_answer answer = useline_list_read(&list_test_list, core_str_from_cstr((const char *)useline_example_names));
    CHECK_EQ_I64(test, answer.fault, USELINE_LIST_GOOD);
    CHECK_EQ_U64(test, answer.line, 0);
    CHECK_EQ_U64(test, list_test_list.screen_count, 2);
    CHECK_EQ_U64(test, list_test_list.element_count, 4);
    answer = useline_list_read(&list_test_list, core_str_from_cstr("names 1\n"));
    CHECK_EQ_I64(test, answer.fault, USELINE_LIST_GOOD);
    CHECK_EQ_U64(test, answer.line, 0);
    CHECK_EQ_U64(test, list_test_list.screen_count, 0);
    CHECK_EQ_U64(test, list_test_list.element_count, 0);
}

static void t_r11_a_name_that_is_not_listed_is_other(ctest_t *test) {
    static const uint32_t lines[] = {3, 4, 6, 7, 9};
    useline_list_answer answer = useline_list_read(&list_test_list, core_str_from_cstr((const char *)useline_example_names));
    CHECK_EQ_I64(test, answer.fault, USELINE_LIST_GOOD);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("marker_sum")), 0x72bd9db3u);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("marker_name")), 0xaf820a3bu);
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        useline_list_test_check_kind(test, lines[index]);
    }
}

static void t_a_visit_has_no_place(ctest_t *test) {
    useline_list_answer answer = useline_list_read(&list_test_list, core_str_from_cstr((const char *)useline_example_names));
    CHECK_EQ_I64(test, answer.fault, USELINE_LIST_GOOD);
    CHECK_EQ_I64(test, useline_read(useline_list_test_good_line(1), &list_test_record), USELINE_GOOD);
    useline_list_test_check_pair(test, "", "", 0);
    CHECK_EQ_I64(test, useline_read(useline_list_test_good_line(8), &list_test_record), USELINE_GOOD);
    useline_list_test_check_pair(test, "", "", 0);
}

static void t_an_empty_list_knows_no_name(ctest_t *test) {
    useline_list_test_expect_fault(test, core_str_from_cstr("names 2\n"), USELINE_LIST_E_FORM, 1);
    CHECK_EQ_I64(test, useline_read(useline_list_test_good_line(3), &list_test_record), USELINE_GOOD);
    useline_list_test_check_pair(test, "other", "other", 2);
}

static void t_two_names_with_one_number_are_refused(ctest_t *test) {
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("list_move_send")), 0x1764ca76u);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("row_icon_shift")), 0x1764ca76u);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("clear_copy_line")), 0x55f249e1u);
    CHECK_EQ_U64(test, useline_number(core_str_from_cstr("edit_move_show")), 0x55f249e1u);
    useline_list_test_start();
    add_row("list_move_send", "plus");
    add_row("row_icon_shift", "plus");
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_TWO_NAMES, 3);
    useline_list_test_start();
    add_row("door", "clear_copy_line");
    add_row("door", "edit_move_show");
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_TWO_NAMES, 3);
}

static void t_one_number_in_two_screens_is_fine(ctest_t *test) {
    useline_list_test_start();
    add_row("door", "clear_copy_line");
    add_row("shop", "edit_move_show");
    useline_list_answer answer = useline_list_read(&list_test_list, core_buf_str(&list_test_buf));
    CHECK_EQ_I64(test, answer.fault, USELINE_LIST_GOOD);
    CHECK_EQ_I64(test, useline_read(useline_list_test_good_line(3), &list_test_record), USELINE_GOOD);
    list_test_record.screen = useline_number(core_str_from_cstr("door"));
    list_test_record.element = 0x55f249e1;
    useline_list_test_check_pair(test, "door", "clear_copy_line", 0);
    list_test_record.screen = useline_number(core_str_from_cstr("shop"));
    useline_list_test_check_pair(test, "shop", "edit_move_show", 0);
}

static void t_an_element_of_a_later_screen_is_other(ctest_t *test) {
    useline_list_test_start();
    add_row("door", "note");
    add_row("shop", "plus");
    useline_list_answer answer = useline_list_read(&list_test_list, core_buf_str(&list_test_buf));
    CHECK_EQ_I64(test, answer.fault, USELINE_LIST_GOOD);
    CHECK_EQ_I64(test, useline_read(useline_list_test_good_line(3), &list_test_record), USELINE_GOOD);
    list_test_record.screen = useline_number(core_str_from_cstr("door"));
    list_test_record.element = useline_number(core_str_from_cstr("plus"));
    useline_list_test_check_pair(test, "door", "other", 1);
}

static void useline_list_test_check_form_changes(ctest_t *test) {
    static const char *const swaps[][2] = {
        {"names 1", "names 2"},
        {"59ffbb85", "59ffbb86"},
        {"59ffbb85", "59FFBB85"},
        {"yes", "maybe"},
        {"TextField", ""},
        {"TextField", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"},
        {"systems/demo_tally\n", "systems/demo_tally\textra\n"},
        {"\tsystems/demo_tally\n", "\n"},
    };
    static const uint32_t lines[] = {1, 2, 2, 2, 2, 2, 2, 2};
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        useline_list_test_replace_once(swaps[index][0], swaps[index][1]);
        useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_FORM, lines[index]);
    }
}

static void useline_list_test_check_more_form_faults(ctest_t *test) {
    core_str_t base = core_str_from_cstr((const char *)useline_example_names);
    useline_list_test_expect_fault(test, (core_str_t){base.ptr, base.len - 1}, USELINE_LIST_E_FORM, 5);
    useline_list_test_replace_once("note\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n",
                                   "note\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n"
                                   "counts\t59ffbb85\tnote\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n");
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_FORM, 3);
    useline_list_test_replace_once("counts\t59ffbb85\tnote\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n"
                                   "counts\t59ffbb85\tplus\tc4adc675\tButton\tyes\tsystems/demo_tally\n",
                                   "counts\t59ffbb85\tplus\tc4adc675\tButton\tyes\tsystems/demo_tally\n"
                                   "counts\t59ffbb85\tnote\t919a0c3d\tTextField\tyes\tsystems/demo_tally\n");
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_FORM, 3);
    useline_list_test_start();
    add_row("shop", "aaa");
    add_row("door", "bbb");
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_FORM, 3);
}

static void t_a_list_of_another_form_is_refused(ctest_t *test) {
    useline_list_test_expect_fault(test, core_str_from_cstr(""), USELINE_LIST_E_FORM, 1);
    useline_list_test_check_form_changes(test);
    useline_list_test_check_more_form_faults(test);
    (void)core_buf_init(&list_test_buf, list_test_text, sizeof list_test_text);
    core_buf_put_str(&list_test_buf, core_str_from_cstr((const char *)useline_example_names));
    core_buf_put_char(&list_test_buf, '\n');
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_FORM, 6);
    useline_list_test_start();
    add_row("counts", "note7");
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_FORM, 2);
    memset(list_test_folder, 'f', USELINE_FOLDER_MOST + 1);
    list_test_folder[USELINE_FOLDER_MOST + 1] = '\0';
    useline_list_test_replace_once("systems/demo_tally", list_test_folder);
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_FORM, 2);
}

static void t_a_name_has_a_longest_length(ctest_t *test) {
    memset(list_test_name, 'a', USELINE_NAME_MOST);
    list_test_name[USELINE_NAME_MOST] = '\0';
    useline_list_test_start();
    add_row("counts", list_test_name);
    useline_list_answer answer = useline_list_read(&list_test_list, core_buf_str(&list_test_buf));
    CHECK_EQ_I64(test, answer.fault, USELINE_LIST_GOOD);
    list_test_name[USELINE_NAME_MOST] = 'a';
    list_test_name[USELINE_NAME_MOST + 1] = '\0';
    useline_list_test_start();
    add_row("counts", list_test_name);
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_FORM, 2);
}

static void useline_list_test_add_screen_name(uint32_t index) {
    list_test_name[0] = 's';
    list_test_name[1] = 'a';
    list_test_name[2] = (char)('a' + (index / 26u));
    list_test_name[3] = (char)('a' + (index % 26u));
    list_test_name[4] = '\0';
    add_row(list_test_name, "plus");
}

static void useline_list_test_add_element_name(uint32_t index) {
    list_test_name[0] = (char)('a' + ((index / 4096u) & 15u));
    list_test_name[1] = (char)('a' + ((index / 256u) & 15u));
    list_test_name[2] = (char)('a' + ((index / 16u) & 15u));
    list_test_name[3] = (char)('a' + (index & 15u));
    list_test_name[4] = '\0';
    add_row("door", list_test_name);
}

static void t_the_list_has_room_for_so_many(ctest_t *test) {
    useline_list_test_start();
    for (uint32_t index = 0; index < USELINE_SCREENS; index++) {
        useline_list_test_add_screen_name(index);
    }
    useline_list_answer answer = useline_list_read(&list_test_list, core_buf_str(&list_test_buf));
    CHECK_EQ_I64(test, answer.fault, USELINE_LIST_GOOD);
    useline_list_test_add_screen_name(USELINE_SCREENS);
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_ROOM, 514);
    useline_list_test_start();
    for (uint32_t index = 0; index < USELINE_ELEMENTS; index++) {
        useline_list_test_add_element_name(index);
    }
    answer = useline_list_read(&list_test_list, core_buf_str(&list_test_buf));
    CHECK_EQ_I64(test, answer.fault, USELINE_LIST_GOOD);
    useline_list_test_add_element_name(USELINE_ELEMENTS);
    useline_list_test_expect_fault(test, core_buf_str(&list_test_buf), USELINE_LIST_E_ROOM, 8194);
}

CTEST_SUITE(
    "useline_list",
    {"the_numbers_are_those_of_the_client", t_the_numbers_are_those_of_the_client},
    {"the_example_list_is_read", t_the_example_list_is_read},
    {"r11_a_name_that_is_not_listed_is_other", t_r11_a_name_that_is_not_listed_is_other},
    {"a_visit_has_no_place", t_a_visit_has_no_place},
    {"an_empty_list_knows_no_name", t_an_empty_list_knows_no_name},
    {"two_names_with_one_number_are_refused", t_two_names_with_one_number_are_refused},
    {"one_number_in_two_screens_is_fine", t_one_number_in_two_screens_is_fine},
    {"an_element_of_a_later_screen_is_other", t_an_element_of_a_later_screen_is_other},
    {"a_list_of_another_form_is_refused", t_a_list_of_another_form_is_refused},
    {"a_name_has_a_longest_length", t_a_name_has_a_longest_length},
    {"the_list_has_room_for_so_many", t_the_list_has_room_for_so_many})
