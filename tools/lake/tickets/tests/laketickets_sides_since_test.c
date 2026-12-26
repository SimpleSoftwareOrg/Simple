#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/tickets/tests/laketickets_sides_kit.h"

enum { SINCE_START = 1798156800 };

static laketickets_item since_item;
static laketickets_difference since_diff;
static char since_out[1024];
static char long_since_line[LAKETICKETS_SIDES_LINE_BYTES];
static char long_since_out[LAKETICKETS_SIDES_LINE_BYTES];

static void load_item(const char *line) {
    (void)laketickets_item_read(&since_item, core_str_from_cstr(line));
}

static const char since_item_three[] =
    "{\"project\":\"amber\",\"number\":3,\"item\":103,\"made\":1798000000,\"changed\":1798000000,\"closed\":null,"
    "\"now\":{\"state\":\"open\",\"title\":\"x\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":0},"
    "\"was\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":0}}";
static const char since_item_seven[] =
    "{\"project\":\"amber\",\"number\":7,\"item\":107,\"made\":1798000000,\"changed\":1798156800,\"closed\":null,"
    "\"now\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"1111111111111111111111111111111111111111111111111111111111111111\","
    "\"parent\":\"amber#1\",\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":1},"
    "\"was\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":0}}";
static const char since_item_eight[] =
    "{\"project\":\"amber\",\"number\":8,\"item\":108,\"made\":1798000000,\"changed\":1798156800,\"closed\":null,"
    "\"now\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":2,\"boxes_ticked\":0},"
    "\"was\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":0}}";
static const char since_item_new[] =
    "{\"project\":\"amber\",\"number\":null,\"item\":113,\"made\":1798000000,\"changed\":1798000000,\"closed\":null,"
    "\"now\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":0},\"was\":null}";
static const char since_item_closed[] =
    "{\"project\":\"amber\",\"number\":11,\"item\":111,\"made\":1798000000,\"changed\":1798000000,\"closed\":1798000000,"
    "\"now\":{\"state\":\"closed\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":0},"
    "\"was\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":0}}";
static const char since_item_both[] =
    "{\"project\":\"amber\",\"number\":null,\"item\":114,\"made\":1798000000,\"changed\":1798000000,\"closed\":1798000000,"
    "\"now\":{\"state\":\"closed\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
    "\"parent\":null,\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":0},\"was\":null}";

static void run_since(ctest_t *test, core_buf_t *out) {
    (void)core_buf_init(out, since_out, sizeof since_out);
    CHECK(test, laketickets_put_since(&since_item, SINCE_START, out));
}

static void check_changed_fields(ctest_t *test) {
    core_buf_t out;
    load_item(since_item_seven);
    run_since(test, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "amber#7 (item 107): changed\n  words: copy them from item 107\n  parent: amber#1\n  boxes: 1 of 2 ticked\n");
    load_item(since_item_eight);
    run_since(test, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "amber#8 (item 108): changed\n  boxes: 0 of 2 ticked\n");
}

static void t_since_a_day_lists_new_changed_and_closed_items(ctest_t *test) {
    core_buf_t out;
    load_item(since_item_three);
    since_item.changed = SINCE_START;
    run_since(test, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "amber#3 (item 103): changed\n  title: x\n");
    check_changed_fields(test);
    load_item(since_item_new);
    since_item.made = SINCE_START;
    since_item.changed = SINCE_START;
    run_since(test, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out),
                 "amber item 113: new\n  state: open\n  title: t\n  words: copy them from item 113\n"
                 "  parent: none\n  order: none\n  boxes: 0 of 1 ticked\n");
    load_item(since_item_closed);
    since_item.closed = SINCE_START;
    run_since(test, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "amber#11 (item 111): closed\n  state: closed\n");
    load_item(since_item_both);
    since_item.made = SINCE_START;
    since_item.closed = SINCE_START;
    run_since(test, &out);
    CHECK(test, core_str_starts_with(core_buf_str(&out), core_str_from_cstr("amber item 114: new, closed\n  state: closed\n")));
    load_item(since_item_three);
    since_item.changed = SINCE_START - 1;
    run_since(test, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "");
}

static void t_a_change_that_was_taken_back_says_so(ctest_t *test) {
    core_buf_t out;
    static const char item_same[] =
        "{\"project\":\"amber\",\"number\":1,\"item\":101,\"made\":1798000000,\"changed\":1798000000,\"closed\":null,"
        "\"now\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":0},"
        "\"was\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[],\"boxes_open\":1,\"boxes_ticked\":0}}";
    load_item(item_same);
    since_item.changed = SINCE_START;
    (void)core_buf_init(&out, since_out, sizeof since_out);
    CHECK(test, laketickets_put_since(&since_item, SINCE_START, &out));
    CHECK_EQ_STR(test, core_buf_cstr(&out), "amber#1 (item 101): changed\n  nothing differs from the last import\n");
}

static void put_repeated_refs(core_buf_t *out, char letter, size_t name_len, uint32_t base_num) {
    for (uint32_t index = 0; index < FMTISSUE_NUMBERS; index++) {
        if (index > 0) core_buf_put_char(out, ',');
        core_buf_put_char(out, '"');
        for (size_t pos = 0; pos < name_len; pos++) core_buf_put_char(out, letter);
        core_buf_put_char(out, '#');
        core_buf_put_u64(out, (uint64_t)base_num + index);
        core_buf_put_char(out, '"');
    }
}

static void build_long_waits(size_t name_len, uint32_t base_num) {
    core_buf_t out;
    (void)core_buf_init(&out, long_since_line, sizeof long_since_line);
    core_buf_put_str(&out, core_str_from_cstr(
        "{\"project\":\"amber\",\"number\":1,\"item\":101,\"made\":1798156800,\"changed\":1798156800,\"closed\":null,"
        "\"now\":{\"state\":\"open\",\"title\":\"t\","
        "\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":["));
    put_repeated_refs(&out, 'p', name_len, base_num);
    core_buf_put_str(&out, core_str_from_cstr(
        "],\"boxes_open\":0,\"boxes_ticked\":0},"
        "\"was\":{\"state\":\"open\",\"title\":\"t\","
        "\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":["));
    put_repeated_refs(&out, 'q', name_len, base_num);
    core_buf_put_str(&out, core_str_from_cstr("],\"boxes_open\":0,\"boxes_ticked\":0}}"));
}

static void t_duplicate_waits_do_not_hide_order_change(ctest_t *test) {
    core_buf_t out;
    static const char dup_two[] =
        "{\"project\":\"amber\",\"number\":1,\"item\":101,\"made\":1798000000,\"changed\":1798156800,\"closed\":null,"
        "\"now\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[\"amber#1\",\"amber#1\"],\"boxes_open\":1,\"boxes_ticked\":0},"
        "\"was\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[\"amber#1\",\"amber#2\"],\"boxes_open\":1,\"boxes_ticked\":0}}";
    static const char dup_three[] =
        "{\"project\":\"amber\",\"number\":1,\"item\":101,\"made\":1798000000,\"changed\":1798156800,\"closed\":null,"
        "\"now\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[\"amber#1\",\"amber#1\",\"amber#2\"],\"boxes_open\":1,\"boxes_ticked\":0},"
        "\"was\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[\"amber#1\",\"amber#2\",\"amber#2\"],\"boxes_open\":1,\"boxes_ticked\":0}}";
    static const char reordered[] =
        "{\"project\":\"amber\",\"number\":1,\"item\":101,\"made\":1798000000,\"changed\":1798156800,\"closed\":null,"
        "\"now\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[\"amber#2\",\"amber#1\"],\"boxes_open\":1,\"boxes_ticked\":0},"
        "\"was\":{\"state\":\"open\",\"title\":\"t\",\"sha256\":\"0000000000000000000000000000000000000000000000000000000000000000\","
        "\"parent\":null,\"waits_for\":[\"amber#1\",\"amber#2\"],\"boxes_open\":1,\"boxes_ticked\":0}}";
    load_item(dup_two);
    run_since(test, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "amber#1 (item 101): changed\n  order: amber#1, amber#1\n");
    load_item(dup_three);
    run_since(test, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "amber#1 (item 101): changed\n  order: amber#1, amber#1, amber#2\n");
    load_item(reordered);
    run_since(test, &out);
    CHECK_EQ_STR(test, core_buf_cstr(&out), "amber#1 (item 101): changed\n  nothing differs from the last import\n");
}

static void check_long_difference(ctest_t *test) {
    core_buf_t out;
    since_diff = (laketickets_difference){&since_item.was, &since_item.now, 101, 0, 1, LAKETICKETS_FIELD_ORDER, LAKETICKETS_CHANGED_BOTH};
    (void)core_buf_init(&out, long_since_out, sizeof long_since_out);
    CHECK(test, laketickets_put_difference(laketickets_kit_book(), &since_diff, &out));
    CHECK(test, !core_buf_overflow(&out));
    CHECK(test, core_buf_len(&out) > LAKETICKETS_SIDES_TEXT_BYTES);
}

static void t_long_order_lines_fit_in_line_buffer(ctest_t *test) {
    core_buf_t out;
    build_long_waits(64, 1000000000u);
    CHECK(test, strlen(long_since_line) < LAKETICKETS_SIDES_LINE_BYTES);
    CHECK(test, laketickets_item_read(&since_item, core_str_from_cstr(long_since_line)));
    laketickets_sides_kit_begin();
    (void)laketickets_kit_said(false);
    check_long_difference(test);
    build_long_waits(130, 1u);
    CHECK(test, strlen(long_since_line) < LAKETICKETS_SIDES_LINE_BYTES);
    CHECK(test, laketickets_item_read(&since_item, core_str_from_cstr(long_since_line)));
    (void)core_buf_init(&out, long_since_out, sizeof long_since_out);
    CHECK(test, laketickets_put_since(&since_item, SINCE_START, &out));
    CHECK(test, !core_buf_overflow(&out));
    CHECK(test, core_buf_len(&out) > LAKETICKETS_SIDES_TEXT_BYTES);
    check_long_difference(test);
}

CTEST_SUITE("laketickets_sides_since",
            {"since_a_day_lists_new_changed_and_closed_items", t_since_a_day_lists_new_changed_and_closed_items},
            {"a_change_that_was_taken_back_says_so", t_a_change_that_was_taken_back_says_so},
            {"duplicate_waits_do_not_hide_order_change", t_duplicate_waits_do_not_hide_order_change},
            {"long_order_lines_fit_in_line_buffer", t_long_order_lines_fit_in_line_buffer})
