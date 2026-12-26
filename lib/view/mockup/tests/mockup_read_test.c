#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/mockup/tests/mockup_kit.h"

enum { READ_BYTES = 65536 };

typedef struct read_pair {
    const char *given;
    const char *fault;
} read_pair;

static const char read_parts[] = "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"pay\",\"note\"]},{\"id\":\"pay\",\"component\":\"Button\","
                                 "\"action\":{\"event\":{\"name\":\"pay\"}}},{\"id\":\"note\",\"component\":\"Text\",\"text\":\"Note\"}";

static core_str_t read_str(const char *text) {
    return core_str_from_cstr(text);
}

static bool read_about(const char *about) {
    mockup_kit_begin();
    mockup_kit_file("about.json", read_str(about));
    mockup_kit_page("1/cart.jsonl", read_parts, "");
    mockup_kit_page("1/done.jsonl", read_parts, "");
    return mockup_kit_read();
}

static bool read_many(uint32_t count) {
    static char bytes[READ_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return false;
    core_buf_put_str(&text, read_str("{\"id\":\"root\",\"component\":\"Column\",\"children\":["));
    for (uint32_t index = 2; index <= count; index++) {
        core_buf_put_str(&text, read_str(index == 2 ? "\"part" : ",\"part"));
        core_buf_put_u64(&text, index);
        core_buf_put_char(&text, '"');
    }
    core_buf_put_str(&text, read_str("]}"));
    for (uint32_t index = 2; index <= count; index++) {
        core_buf_put_str(&text, read_str(",{\"id\":\"part"));
        core_buf_put_u64(&text, index);
        core_buf_put_str(&text, read_str("\",\"component\":\"Text\",\"text\":\"a\"}"));
    }
    return mockup_kit_one(core_buf_cstr(&text), "");
}

static void t_three_hundred_parts_pass(ctest_t *test) {
    CHECK(test, read_many(MOCKUP_PARTS_MAX));
    CHECK_EQ_U64(test, mockup_kit_set()->parts[0][0], MOCKUP_PARTS_MAX);
    CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, mockup_kit_surface()->comp_count, MOCKUP_PARTS_MAX + MOCKUP_OWN_PARTS + 1);
    CHECK(test, !read_many(MOCKUP_PARTS_MAX + 1));
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: part301: is part 301, and 300 is the most");
}

static void t_a_tap_to_nowhere_is_refused(ctest_t *test) {
    static const read_pair rows[] = {
        {"{\"title\":\"Pay\",\"why\":{\"1\":\"One\"},\"taps\":[{\"page\":\"cart\",\"part\":\"pay\",\"next\":\"thanks\"}]}",
         "about.json: pay: thanks is not a screen, but a tap leads there"},
        {"{\"title\":\"Pay\",\"why\":{\"1\":\"One\"},\"taps\":[{\"page\":\"shop\",\"part\":\"pay\",\"next\":\"done\"}]}",
         "about.json: pay: shop is not a screen, but a tap starts there"},
        {"{\"title\":\"Pay\",\"why\":{\"1\":\"One\"},\"taps\":[{\"page\":\"cart\",\"part\":\"sum\",\"next\":\"done\"}]}",
         "about.json: sum is in no variant of its screen, but a tap starts there"},
        {"{\"title\":\"Pay\",\"why\":{\"1\":\"One\"},\"taps\":[{\"page\":\"cart\",\"part\":\"note\",\"next\":\"done\"}]}",
         "1/cart.jsonl: note: has no action, but a tap starts here"},
        {"{\"title\":\"Pay\",\"why\":{\"1\":\"One\"},\"taps\":[{\"page\":\"cart\",\"part\":\"pay\",\"next\":\"done\"},"
         "{\"page\":\"cart\",\"part\":\"pay\",\"next\":\"cart\"}]}", "about.json: pay: has two taps on one screen"},
        {"{\"title\":\"Pay\",\"why\":{\"1\":\"One\"},\"start\":\"shop\"}", "about.json: shop is not a screen, but start names it"},
        {"{\"title\":\"\",\"why\":{\"1\":\"One\"}}", "about.json: title needs 1 to 80 readable bytes"},
        {"{\"title\":\"Pay\",\"why\":{\"1\":\"One\",\"2\":\"Two\"}}", "about.json: why needs one sentence for each variant"},
        {"{\"title\":\"Pay\"}", "about.json: why needs one sentence for each variant"},
        {"[]", "about.json: is not one JSON object of at most 16384 bytes"},
    };
    for (uint32_t index = 0; index < sizeof rows / sizeof *rows; index++) {
        CHECK(test, !read_about(rows[index].given));
        CHECK_EQ_STR(test, mockup_kit_fault(), rows[index].fault);
    }
    CHECK(test, read_about("{\"title\":\"Pay\",\"why\":{\"1\":\"One\"},\"drawn\":\"by hand\"}"));
    CHECK_EQ_U64(test, mockup_kit_set()->start, 0);
}

static void t_a_bad_page_is_named(ctest_t *test) {
    static const read_pair rows[] = {
        {"{\"id\":\"pay\",\"component\":\"Text\"},{\"id\":\"pay\",\"component\":\"Text\"}", "1/cart.jsonl: pay: stands in this page twice"},
        {"{\"id\":\"pay\",\"component\":\"Card\",\"child\":\"gone\"}", "1/cart.jsonl: pay: gone is not a part of this page"},
        {"{\"id\":\"pay\",\"component\":\"Card\",\"child\":\"pay\"}", "1/cart.jsonl: pay: pay stands at two places of the page"},
        {"{\"id\":\"pay\",\"component\":\"Text\"},{\"id\":\"lost\",\"component\":\"Text\"}", "1/cart.jsonl: lost: is not reached from root"},
        {"{\"id\":\"pay\",\"component\":\"Text\"},{\"id\":\"one\",\"component\":\"Card\",\"child\":\"two\"},"
         "{\"id\":\"two\",\"component\":\"Card\",\"child\":\"one\"}", "1/cart.jsonl: one: is not reached from root"},
        {"{\"id\":\"pay-now\",\"component\":\"Text\"}", "1/cart.jsonl: pay-now: a part needs an id of 1 to 60 letters, digits and _"},
        {"{\"id\":\"pay\",\"component\":\"List\",\"children\":{\"path\":\"/rows\"}}", "1/cart.jsonl: pay: children must be ids, or path and componentId"},
        {"{\"id\":\"pay\",\"component\":\"Text\",\"text\":{\"@path\":\"/sum\",\"now\":1}}", "1/cart.jsonl: pay: text has an @path that is not one text alone"},
        {"{\"id\":\"pay\",\"component\":\"Text\"},", "1/cart.jsonl: a line is not JSON, too deep or too large"},
    };
    for (uint32_t index = 0; index < sizeof rows / sizeof *rows; index++) {
        CHECK(test, !mockup_kit_part(rows[index].given));
        CHECK_EQ_STR(test, mockup_kit_fault(), rows[index].fault);
    }
    CHECK(test, !mockup_kit_one("{\"id\":\"root\",\"component\":\"Text\",\"text\":\"a\"}", ""));
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: root must be a Column, a Row or a Card");
    CHECK(test, !mockup_kit_one("{\"id\":\"pay\",\"component\":\"Text\",\"text\":\"a\"}", ""));
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: root is missing");
}

static void t_the_data_stands_in_one_piece(ctest_t *test) {
    static const read_pair rows[] = {
        {"\"a\":null", "1/cart.jsonl: a has no value: leave it out"},
        {"\"a b\":1", "1/cart.jsonl: a b cannot be a name in the data"},
        {"\"0\":1", "1/cart.jsonl: 0 cannot be a name in the data"},
        {"\"constructor\":1", "1/cart.jsonl: constructor cannot be a name in the data"},
    };
    for (uint32_t index = 0; index < sizeof rows / sizeof *rows; index++) {
        CHECK(test, !mockup_kit_one(read_parts, rows[index].given));
        CHECK_EQ_STR(test, mockup_kit_fault(), rows[index].fault);
    }
}

static void read_line(ctest_t *test, const char *line, const char *fault) {
    mockup_kit_begin();
    mockup_kit_file("about.json", read_str(mockup_kit_about));
    mockup_kit_file("1/cart.jsonl", read_str(line));
    CHECK(test, !mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), fault);
}

static void t_only_three_messages_are_known(ctest_t *test) {
    read_line(test, "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"page\"}}", "1/cart.jsonl: a line is a message that a mockup cannot have");
    read_line(test, "{\"version\":\"0.9\",\"createSurface\":{\"surfaceId\":\"page\"}}", "1/cart.jsonl: a line is not one message of version 1.0");
    read_line(test, "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"page\",\"components\":[]}}",
              "1/cart.jsonl: surfaceId must be the one of createSurface, which comes first");
    read_line(test, "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"page\",\"catalogId\":\"other\"}}",
              "1/cart.jsonl: catalogId must be the basic catalog of A2UI 1.0");
    read_line(test, "{\"version\":\"1.0\",\"createSurface\":{\"catalogId\":\"other\"}}", "1/cart.jsonl: surfaceId is missing");
    read_line(test, "\n", "1/cart.jsonl: has no createSurface");
}

static void t_every_variant_has_every_screen(ctest_t *test) {
    mockup_kit_begin();
    mockup_kit_file("about.json", read_str("{\"title\":\"Pay\",\"why\":{\"1\":\"One\",\"2\":\"Two\"}}"));
    mockup_kit_page("1/cart.jsonl", read_parts, "");
    mockup_kit_page("2/cart.jsonl", read_parts, "");
    mockup_kit_page("2/bill.jsonl", read_parts, "");
    CHECK(test, !mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/bill.jsonl: is missing: every variant has every screen");
    mockup_kit_page("1/bill.jsonl", read_parts, "");
    CHECK(test, mockup_kit_read());
    CHECK_EQ_U64(test, mockup_kit_set()->variant_count, 2);
    CHECK_EQ_STR(test, mockup_kit_set()->screens[0], "bill");
    CHECK_EQ_STR(test, mockup_kit_set()->screens[1], "cart");
    mockup_kit_page("4/cart.jsonl", read_parts, "");
    CHECK(test, !mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), "4/cart.jsonl: is not about.json and not VARIANT/PAGE.jsonl");
}

static void t_nine_screens_are_too_many(ctest_t *test) {
    static const char *const names[] = {"1/s1.jsonl", "1/s2.jsonl", "1/s3.jsonl", "1/s4.jsonl", "1/s5.jsonl", "1/s6.jsonl", "1/s7.jsonl", "1/s8.jsonl",
                                        "1/s9.jsonl"};
    mockup_kit_begin();
    mockup_kit_file("about.json", read_str(mockup_kit_about));
    for (uint32_t index = 0; index < MOCKUP_SCREENS_MAX; index++) mockup_kit_page(names[index], read_parts, "");
    CHECK(test, mockup_kit_read());
    mockup_kit_page(names[MOCKUP_SCREENS_MAX], read_parts, "");
    CHECK(test, !mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/s9.jsonl: is screen 9, and 8 is the most");
}

static bool read_newlines(uint32_t count) {
    static char data_bytes[READ_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, data_bytes, sizeof data_bytes)) return false;
    core_buf_put_str(&text, read_str("\"a\":\""));
    for (uint32_t index = 0; index < count; index++) core_buf_put_str(&text, read_str("\\n"));
    core_buf_put_char(&text, '"');
    return mockup_kit_one(read_parts, core_buf_cstr(&text));
}

static void t_a_datum_is_not_larger_than_its_room(ctest_t *test) {
    enum { FIT_ESCAPES = 9557, ROOM_ESCAPES = 10910, WRITE_ESCAPES = 11000 };
    CHECK(test, read_newlines(FIT_ESCAPES));
    CHECK_EQ_I64(test, mockup_kit_show(1, 0), A2UI_VIEW_OK);
    CHECK(test, !read_newlines(FIT_ESCAPES + 1));
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: a has more than 57344 bytes when it is drawn");
    CHECK(test, !read_newlines(ROOM_ESCAPES));
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: a has more than 57344 bytes when it is drawn");
    CHECK(test, !read_newlines(WRITE_ESCAPES));
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: a has more than 57344 bytes when it is drawn");
}

static void t_a_page_is_not_larger_than_its_room(ctest_t *test) {
    static char page[MOCKUP_PAGE_MAX + 1];
    memset(page, ' ', sizeof page);
    mockup_kit_begin();
    mockup_kit_file("about.json", read_str(mockup_kit_about));
    mockup_kit_file("1/cart.jsonl", (core_str_t){.ptr = page, .len = sizeof page});
    CHECK(test, !mockup_kit_read());
    CHECK_EQ_STR(test, mockup_kit_fault(), "1/cart.jsonl: has more than 49152 bytes");
}

CTEST_SUITE("mockup_read", {"three_hundred_parts_pass", t_three_hundred_parts_pass}, {"a_tap_to_nowhere_is_refused", t_a_tap_to_nowhere_is_refused},
            {"a_bad_page_is_named", t_a_bad_page_is_named}, {"the_data_stands_in_one_piece", t_the_data_stands_in_one_piece},
            {"only_three_messages_are_known", t_only_three_messages_are_known},
            {"every_variant_has_every_screen", t_every_variant_has_every_screen}, {"nine_screens_are_too_many", t_nine_screens_are_too_many},
            {"a_datum_is_not_larger_than_its_room", t_a_datum_is_not_larger_than_its_room},
            {"a_page_is_not_larger_than_its_room", t_a_page_is_not_larger_than_its_room})
