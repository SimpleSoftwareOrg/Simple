#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/tickets/tests/laketickets_sides_kit.h"

enum { LIST_NOW = 1798156800 };

static char day_line_buf[256];
static char big_item_buf[8192];

static void t_a_list_that_was_cut_off_is_never_equal(ctest_t *test) {
    core_buf_t out;
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_kit_ticket(2, "OPEN", laketickets_kit_work);
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_item(2, 102, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_more(LAKETICKETS_HERE, 1);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "cut");
    CHECK_EQ_I64(test, laketickets_sides_exit(laketickets_sides_kit_sides()->code, 0), 2);
    (void)core_buf_init(&out, day_line_buf, sizeof day_line_buf);
    CHECK(test, !laketickets_put_day(laketickets_sides_kit_sides(), &out));
    laketickets_sides_kit_more(LAKETICKETS_HERE, 0);
    laketickets_sides_kit_more(LAKETICKETS_THERE, 1);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "cut");
    laketickets_kit_ticket(3, "OPEN", laketickets_kit_work);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "cut");
    CHECK_EQ_U64(test, laketickets_sides_differences(laketickets_sides_kit_sides()), 0);
}

static void check_made(ctest_t *test, laketickets_side side, uint64_t made, const char *wanted) {
    int exit_code = strcmp(wanted, "") == 0 ? 0 : 2;
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_made(side, made);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), wanted);
    CHECK_EQ_I64(test, laketickets_sides_exit(laketickets_sides_kit_sides()->code, 0), exit_code);
}

static void t_an_old_list_is_exit_2(ctest_t *test) {
    check_made(test, LAKETICKETS_HERE, LIST_NOW - 93600, "");
    check_made(test, LAKETICKETS_HERE, LIST_NOW - 93601, "old");
    check_made(test, LAKETICKETS_THERE, LIST_NOW - 93600, "");
    check_made(test, LAKETICKETS_THERE, LIST_NOW - 93601, "old");
    check_made(test, LAKETICKETS_HERE, LIST_NOW + 300, "");
    check_made(test, LAKETICKETS_HERE, LIST_NOW + 301, "ahead");
    check_made(test, LAKETICKETS_THERE, LIST_NOW + 300, "");
    check_made(test, LAKETICKETS_THERE, LIST_NOW + 301, "ahead");
}

static void check_bad_head(ctest_t *test, laketickets_side side, const char *head, const char *wanted) {
    laketickets_sides_kit_begin();
    laketickets_sides_kit_head(side, head);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), wanted);
    CHECK_EQ_I64(test, laketickets_sides_exit(laketickets_sides_kit_sides()->code, 0), 2);
}

static void t_a_missing_project_is_exit_2(ctest_t *test) {
    check_bad_head(test, LAKETICKETS_HERE, "{\"made\":1798156800,\"projects\":[{\"name\":\"birch\",\"count\":0}]}", "missing");
    check_bad_head(test, LAKETICKETS_THERE, "{\"made\":1798156800,\"projects\":[{\"name\":\"birch\",\"count\":0}]}", "missing");
    check_bad_head(test, LAKETICKETS_HERE, "{\"made\":1798156800,\"projects\":[]}", "broken");
    check_bad_head(test, LAKETICKETS_THERE, "{}", "broken");
}

static void t_more_items_than_the_head_says_are_refused(ctest_t *test) {
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_sides_kit_head(LAKETICKETS_THERE, "{\"made\":1798156800,\"projects\":[{\"name\":\"amber\",\"count\":1}]}");
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_item(2, 102, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "broken");
}

static void t_items_out_of_order_are_refused(ctest_t *test) {
    laketickets_sides_kit_begin();
    laketickets_sides_kit_item(2, 102, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "broken");
    laketickets_sides_kit_begin();
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "broken");
    laketickets_sides_kit_begin();
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_item(1, 102, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "broken");
    laketickets_sides_kit_begin();
    laketickets_sides_kit_item(0, 114, &laketickets_sides_kit_usual, NULL);
    laketickets_sides_kit_item(0, 113, &laketickets_sides_kit_usual, NULL);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "broken");
    laketickets_sides_kit_begin();
    laketickets_sides_kit_item(0, 113, &laketickets_sides_kit_usual, NULL);
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "broken");
}

static void build_waits_item(uint32_t wait_count) {
    core_buf_t out;
    static const char prefix[] =
        "{\"project\":\"amber\",\"number\":1,\"item\":101,\"made\":1,\"changed\":1,\"closed\":null,"
        "\"now\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[";
    static const char suffix[] =
        "],\"boxes_open\":0,\"boxes_ticked\":0},"
        "\"was\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0}}";
    (void)core_buf_init(&out, big_item_buf, sizeof big_item_buf);
    core_buf_put_str(&out, core_str_from_cstr(prefix));
    for (uint32_t index = 0; index < wait_count; index++) {
        if (index > 0) core_buf_put_char(&out, ',');
        core_buf_put_str(&out, core_str_from_cstr("\"amber#1\""));
    }
    core_buf_put_str(&out, core_str_from_cstr(suffix));
}

static const char *const bad_items[] = {
    "{\"project\":\"amber\",\"number\":1,\"item\":1,\"made\":1,\"changed\":1,\"closed\":null,"
    "\"now\":{\"state\":\"open\",\"title\":\"t\","
    "\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0}}",
    "{\"project\":\"amber\",\"number\":1,\"item\":1,\"made\":1,\"changed\":1,\"closed\":null,"
    "\"now\":{\"state\":\"open\",\"title\":\"t\","
    "\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0},\"was\":null}",
    "{\"project\":\"amber\",\"number\":null,\"item\":1,\"made\":1,\"changed\":1,\"closed\":null,"
    "\"now\":{\"state\":\"closed\",\"title\":\"t\","
    "\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0},\"was\":null}",
    "{\"project\":\"amber\",\"number\":null,\"item\":1,\"made\":1,\"changed\":1,\"closed\":1,"
    "\"now\":{\"state\":\"open\",\"title\":\"t\","
    "\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0},\"was\":null}",
    "{\"project\":\"amber\",\"number\":null,\"item\":1,\"made\":1,\"changed\":1,\"closed\":null,"
    "\"now\":{\"state\":\"open\",\"title\":\"t\","
    "\"sha256\":\"000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0},\"was\":null}",
    "{\"project\":\"amber\",\"number\":null,\"item\":1,\"made\":1,\"changed\":1,\"closed\":null,"
    "\"now\":{\"state\":\"open\",\"title\":\"t\","
    "\"sha256\":\"A000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0},\"was\":null}",
    "{\"project\":\"amber\",\"number\":0,\"item\":1,\"made\":1,\"changed\":1,\"closed\":null,"
    "\"now\":{\"state\":\"open\",\"title\":\"t\","
    "\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0},\"was\":null}",
    "{\"project\":\"amber\",\"project\":\"amber\",\"number\":null,\"item\":1,\"made\":1,\"changed\":1,\"closed\":null,"
    "\"now\":{\"state\":\"open\",\"title\":\"t\","
    "\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0},\"was\":null}",
    "{\"project\":\"amber\",\"number\":null",
};

static void t_a_line_that_is_no_item_is_refused(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof bad_items / sizeof bad_items[0]; index++) {
        laketickets_sides_kit_begin();
        laketickets_sides_kit_raw(bad_items[index]);
        CHECK_EQ_STR(test, laketickets_sides_kit_said(), "broken");
    }
    build_waits_item(129);
    laketickets_sides_kit_begin();
    laketickets_sides_kit_raw(big_item_buf);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "broken");
    build_waits_item(128);
    laketickets_sides_kit_begin();
    laketickets_sides_kit_raw(big_item_buf);
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "amber#1 ticket only there");
}

static void t_other_projects_are_passed_over(ctest_t *test) {
    laketickets_sides_kit_begin();
    laketickets_kit_ticket(1, "OPEN", laketickets_kit_work);
    laketickets_sides_kit_head(LAKETICKETS_THERE,
                               "{\"made\":1798156800,\"projects\":[{\"name\":\"amber\",\"count\":1},{\"name\":\"birch\",\"count\":1}]}");
    laketickets_sides_kit_item(1, 101, &laketickets_sides_kit_usual, &laketickets_sides_kit_usual);
    laketickets_sides_kit_raw(
        "{\"project\":\"birch\",\"number\":1,\"item\":201,\"made\":1,\"changed\":1,\"closed\":null,"
        "\"now\":{\"state\":\"open\",\"title\":\"b\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0},"
        "\"was\":{\"state\":\"open\",\"title\":\"b\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[],\"boxes_open\":0,\"boxes_ticked\":0}}");
    CHECK_EQ_STR(test, laketickets_sides_kit_said(), "");
    CHECK_EQ_U64(test, laketickets_sides_kit_sides()->compared[0], 1);
}

CTEST_SUITE("laketickets_sides_lists",
            {"a_list_that_was_cut_off_is_never_equal", t_a_list_that_was_cut_off_is_never_equal},
            {"an_old_list_is_exit_2", t_an_old_list_is_exit_2},
            {"a_missing_project_is_exit_2", t_a_missing_project_is_exit_2},
            {"more_items_than_the_head_says_are_refused", t_more_items_than_the_head_says_are_refused},
            {"items_out_of_order_are_refused", t_items_out_of_order_are_refused},
            {"a_line_that_is_no_item_is_refused", t_a_line_that_is_no_item_is_refused},
            {"other_projects_are_passed_over", t_other_projects_are_passed_over})
