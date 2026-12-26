#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/tickets/tests/laketickets_kit.h"

static laketickets_book read_book;

static size_t fail_after_open(void *context, char *place, size_t room) {
    bool *sent = (bool *)context;
    if (*sent || room == 0) return SIZE_MAX;
    *sent = true;
    place[0] = '[';
    return 1;
}

static void start_read_book(void) {
    laketickets_project project = {core_str_from_cstr("amber"), core_str_from_cstr("demo/amber"), 0, false};
    uint32_t line = 0;
    laketickets_start(&read_book);
    (void)laketickets_add_project(&read_book, &project);
    (void)laketickets_add_members(&read_book, core_str_from_cstr("rosa\n"), &line);
}

static void t_what_cannot_be_read_is_a_row(ctest_t *test) {
    const laketickets_count *count;
    laketickets_kit_begin();
    laketickets_kit_broken();
    CHECK_EQ_STR(test, laketickets_kit_said(false),
                 "0 look[unreadable]; 0 look[unreadable]; 0 look[unreadable]; 0 look[unreadable]; 0 look[unreadable]; "
                 "7 look[unreadable]; 8 look[unreadable]; 9 look[unreadable]; 10 look[unreadable]; 4294967295 task");
    count = &laketickets_kit_book()->counts[0];
    CHECK_EQ_U64(test, count->listed, 10);
    CHECK_EQ_U64(test, count->rows, 10);
}

static void t_other_keys_are_passed_over(ctest_t *test) {
    laketickets_kit_begin();
    laketickets_kit_raw("{\"labels\":[{\"name\":\"x\",\"more\":[1,{}]}],\"number_of\":3,\"number\":1,\"state\":\"OPEN\","
                        "\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n\",\"author\":{\"login\":\"rosa\"}}");
    CHECK_EQ_STR(test, laketickets_kit_said(false), "1 task");
}

static void t_an_author_may_be_gone(ctest_t *test) {
    const laketickets_book *book;
    laketickets_kit_begin();
    laketickets_kit_raw("{\"number\":1,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n\",\"author\":null}");
    laketickets_kit_raw("{\"number\":2,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n\",\"author\":{}}");
    laketickets_kit_raw("{\"number\":3,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n\","
                        "\"author\":{\"name\":[{}],\"login\":\"ROSA\"}}");
    CHECK_EQ_STR(test, laketickets_kit_said(false), "1 task; 2 task; 3 task");
    book = laketickets_kit_book();
    CHECK(test, !book->rows[0].is_user && !book->rows[1].is_user && book->rows[2].is_user);
}

static void t_no_list_is_said(ctest_t *test) {
    static const char *const bad[] = {"", "{}", "[", "[{\"number\":1}", "[] 1", "[{\"number\":1,}]"};
    for (uint32_t index = 0; index < 6; index++) {
        start_read_book();
        CHECK_EQ_I64(test, laketickets_kit_read_text(&read_book, 0, core_str_from_cstr(bad[index]), 3), LAKETICKETS_NO_LIST);
    }
    start_read_book();
    CHECK_EQ_I64(test, laketickets_kit_read_text(&read_book, 0, core_str_from_cstr("[]"), 1), LAKETICKETS_DONE);
    CHECK_EQ_U64(test, read_book.row_count, 0);
}

static void t_a_file_that_breaks_off_is_said(ctest_t *test) {
    bool sent = false;
    laketickets_source source = {fail_after_open, &sent};
    start_read_book();
    CHECK_EQ_I64(test, laketickets_read(&read_book, 0, &source), LAKETICKETS_UNREAD);
}

static void check_fault(ctest_t *test, laketickets_code code, const char *wanted) {
    char place[128];
    core_buf_t line;
    CHECK(test, core_buf_init(&line, place, sizeof place));
    laketickets_put_fault(code, "lists/amber.json", &line);
    CHECK_EQ_STR(test, core_buf_cstr(&line), wanted);
}

static void t_a_fault_names_its_file(ctest_t *test) {
    check_fault(test, LAKETICKETS_DONE, "");
    check_fault(test, LAKETICKETS_UNREAD, "tickets: cannot read lists/amber.json\n");
    check_fault(test, LAKETICKETS_NO_LIST, "tickets: no whole JSON list in lists/amber.json\n");
    check_fault(test, LAKETICKETS_TOO_MANY, "tickets: too many tickets, stopped in lists/amber.json\n");
}

static void check_title(ctest_t *test, const char *input, const char *wanted, uint32_t length) {
    const laketickets_row *row;
    laketickets_kit_begin();
    laketickets_kit_titled(1, input, "");
    (void)laketickets_kit_said(false);
    row = &laketickets_kit_book()->rows[0];
    CHECK_EQ_U64(test, row->title_length, length);
    if (wanted != NULL) CHECK_EQ_MEM(test, row->title, row->title_length, wanted, length);
}

static void t_titles_are_clean(ctest_t *test) {
    static char long_a[202];
    static char long_b[202];
    static char long_c[201];
    memset(long_a, 'x', 201);
    long_a[201] = '\0';
    memset(long_b, 'x', 199);
    memcpy(long_b + 199, "\xc3\xab", 3);
    memset(long_c, 'x', 198);
    memcpy(long_c + 198, "\xc3\xab", 3);
    check_title(test, "a\tb\nc", "a b c", 5);
    check_title(test, "a\xe2\x80\xae" "b\xe2\x80\x8b" "c\xc2\x85" "d", "abcd", 4);
    check_title(test, "a\x7f" "b", "a b", 3);
    check_title(test, long_a, NULL, 200);
    check_title(test, long_b, NULL, 199);
    check_title(test, long_c, NULL, 200);
}

static void t_members_and_projects_are_checked(ctest_t *test) {
    static char too_long[66];
    uint32_t line = 0;
    laketickets_project bad_projects[6] = {
        {core_str_from_cstr(""), core_str_from_cstr("a/b"), 0, false},
        {core_str_from_cstr("a b"), core_str_from_cstr("a/b"), 0, false},
        {core_str_from_cstr("amber"), core_str_from_cstr("a/b"), 0, false},
        {core_str_from_cstr("other"), core_str_from_cstr("demo"), 0, false},
        {core_str_from_cstr("other"), core_str_from_cstr("a/b/c"), 0, false},
        {core_str_from_cstr("other"), core_str_from_cstr("Demo/Amber"), 0, false},
    };
    memset(too_long, 'a', 65);
    too_long[65] = '\0';
    laketickets_start(&read_book);
    CHECK(test, laketickets_add_members(&read_book, core_str_from_cstr("a\n# b\n\n c \n"), &line));
    CHECK_EQ_U64(test, read_book.member_count, 2);
    CHECK(test, !laketickets_add_members(&read_book, core_str_from_cstr("a\nb c\n"), &line));
    CHECK_EQ_U64(test, line, 2);
    CHECK(test, !laketickets_add_members(&read_book, core_str_from_cstr(too_long), &line));
    CHECK_EQ_U64(test, line, 1);
    start_read_book();
    for (uint32_t index = 0; index < 6; index++) CHECK(test, !laketickets_add_project(&read_book, &bad_projects[index]));
}

static void t_unreadable_closed_is_closed(ctest_t *test) {
    const laketickets_count *count;
    laketickets_kit_begin();
    laketickets_kit_raw("{\"number\":5,\"state\":\"CLOSED\"}");
    laketickets_kit_raw("{\"number\":6,\"state\":\"OPEN\",\"title\":\"t\","
                        "\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\nPart of #5.\\n\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":7,\"state\":\"CLOSED\",\"state\":\"OPEN\",\"title\":\"t\","
                        "\"body\":\"\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":8,\"state\":\"OPEN\",\"title\":\"t\","
                        "\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\nPart of #7.\\n\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":9,\"state\":\"OPEN\",\"title\":\"t\",\"author\":{\"login\":\"rosa\"}}");
    laketickets_kit_raw("{\"number\":10,\"state\":\"OPEN\",\"title\":\"t\","
                        "\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\nPart of #9.\\n\",\"author\":{\"login\":\"rosa\"}}");
    CHECK_EQ_STR(test, laketickets_kit_said(false), "6 look[parent closed]; 8 look[parent closed]; 9 look[unreadable]; 10 part");
    count = &laketickets_kit_book()->counts[0];
    CHECK_EQ_U64(test, count->listed, 6);
    CHECK_EQ_U64(test, count->closed, 2);
    CHECK_EQ_U64(test, count->rows, 4);
}

CTEST_SUITE("laketickets_read",
            {"what_cannot_be_read_is_a_row", t_what_cannot_be_read_is_a_row},
            {"unreadable_closed_is_closed", t_unreadable_closed_is_closed},
            {"other_keys_are_passed_over", t_other_keys_are_passed_over},
            {"an_author_may_be_gone", t_an_author_may_be_gone},
            {"no_list_is_said", t_no_list_is_said},
            {"a_file_that_breaks_off_is_said", t_a_file_that_breaks_off_is_said},
            {"a_fault_names_its_file", t_a_fault_names_its_file},
            {"titles_are_clean", t_titles_are_clean},
            {"members_and_projects_are_checked", t_members_and_projects_are_checked})
