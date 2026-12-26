#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/boxorder/boxorder.h"

enum { DELETE_BYTE = 127, FIRST_PRINTED = 32, KINDS = 3 };

static const char sample[] =
    "boxorder 1\ncwd /work/box\nenv HOME=/work/box/home\nenv EMPTY=\narg /usr/bin/tool\narg run  two words \narg \narg \xc3\xa9\n"
    "clear /usr/bin/tool\nclear rm\nend\n";
static const char smallest[] = "boxorder 1\ncwd /\narg /\nend\n";

static boxorder order;
static char store[BOXORDER_BYTES];
static char text[BOXORDER_TEXT_BYTES + 1];
static char filler[BOXORDER_BYTES];
static const boxorder zeros;

static bool reads(const char *bytes, size_t len) {
    memset(&order, 0x5A, sizeof order);
    return boxorder_read(&order, store, (core_str_t){bytes, len});
}

static bool is_refused(const char *bytes, size_t len) {
    return !reads(bytes, len) && memcmp(&order, &zeros, sizeof zeros) == 0;
}

static void expect_there_and_back(ctest_t *test, const char *bytes, size_t len) {
    CHECK(test, reads(bytes, len));
    CHECK_EQ_U64(test, boxorder_write(text, &order), len);
    CHECK(test, memcmp(text, bytes, len) == 0);
}

static char **list_of(uint32_t kind) {
    char **const lists[KINDS] = {order.environment, order.arguments, order.clear};
    return lists[kind];
}

static const size_t most[KINDS] = {BOXORDER_ENVIRONMENT, BOXORDER_ARGUMENTS, BOXORDER_CLEAR};

static void fill(uint32_t kind, size_t count) {
    static char values[KINDS][5] = {"A=b", "/one", "/two"};
    for (size_t place = 0; place < count; place++) {
        list_of(kind)[place] = values[kind];
    }
}

static void begin_small(void) {
    static char root[] = "/";
    memset(&order, 0, sizeof order);
    order.cwd = root;
    order.arguments[0] = root;
}

static void fill_all(size_t last_argument) {
    static char last[BOXORDER_BYTES];
    memset(last, 'x', last_argument);
    last[last_argument] = '\0';
    begin_small();
    for (uint32_t kind = 0; kind < KINDS; kind++) {
        fill(kind, most[kind]);
    }
    order.arguments[BOXORDER_ARGUMENTS - 1] = last;
}

static void t_an_order_reads_back_equal(ctest_t *test) {
    size_t shortest;
    expect_there_and_back(test, smallest, sizeof smallest - 1u);
    expect_there_and_back(test, sample, sizeof sample - 1u);
    CHECK_EQ_STR(test, order.cwd, "/work/box");
    CHECK_EQ_STR(test, order.environment[0], "HOME=/work/box/home");
    CHECK_EQ_STR(test, order.environment[1], "EMPTY=");
    CHECK(test, order.environment[2] == NULL);
    CHECK_EQ_STR(test, order.arguments[1], "run  two words ");
    CHECK_EQ_STR(test, order.arguments[2], "");
    CHECK(test, order.arguments[3] != NULL && order.arguments[4] == NULL);
    CHECK_EQ_STR(test, order.clear[1], "rm");
    CHECK(test, order.clear[2] == NULL);
    fill_all(0);
    shortest = boxorder_write(text, &order);
    CHECK(test, shortest > 0u);
    fill_all(BOXORDER_BYTES - shortest);
    CHECK_EQ_U64(test, boxorder_write(text, &order), BOXORDER_BYTES);
    memcpy(filler, text, sizeof filler);
    expect_there_and_back(test, filler, sizeof filler);
    fill_all(BOXORDER_BYTES - shortest + 1u);
    CHECK_EQ_U64(test, boxorder_write(text, &order), 0);
}

static void t_a_text_that_is_too_long_is_refused(ctest_t *test) {
    static const char tail[] = "\nend\n";
    size_t closing = sizeof tail - 1u;
    for (size_t len = BOXORDER_BYTES; len <= BOXORDER_BYTES + 1; len++) {
        memset(text, 'x', sizeof text);
        memcpy(text, smallest, sizeof smallest - 1u - closing);
        memcpy(text + len - closing, tail, closing);
        CHECK(test, reads(text, len) == (len == BOXORDER_BYTES));
    }
    CHECK(test, memcmp(&order, &zeros, sizeof zeros) == 0);
}

static void t_an_order_cut_at_any_byte_is_refused(ctest_t *test) {
    for (size_t len = 0; len < sizeof sample - 1u; len++) {
        CHECK(test, is_refused(sample, len));
    }
    CHECK(test, reads(sample, sizeof sample - 1u));
}

static void t_one_entry_too_many_is_refused(ctest_t *test) {
    static const char *const lines[KINDS] = {"env A=b\n", "arg /one\n", "clear /two\n"};
    for (uint32_t kind = 0; kind < KINDS; kind++) {
        size_t len;
        char *at;
        begin_small();
        fill(kind, most[kind]);
        len = boxorder_write(text, &order);
        CHECK(test, len > 0u);
        CHECK(test, reads(text, len));
        at = strstr(text, lines[kind]);
        CHECK(test, at != NULL);
        memmove(at + strlen(lines[kind]), at, len - (size_t)(at - text));
        CHECK(test, is_refused(text, len + strlen(lines[kind])));
        begin_small();
        fill(kind, most[kind] + 1u);
        CHECK_EQ_U64(test, boxorder_write(text, &order), 0);
    }
}

static size_t write_with(uint32_t line, char byte) {
    static char value[] = "/a=?b";
    char **const places[] = {&order.cwd, &order.environment[0], &order.arguments[0], &order.arguments[1], &order.clear[0], &order.clear[1]};
    begin_small();
    fill(2, 1);
    value[3] = byte;
    *places[line] = value;
    return boxorder_write(text, &order);
}

static void t_a_line_break_or_control_byte_is_refused(ctest_t *test) {
    for (uint32_t line = 0; line < 6u; line++) {
        for (int32_t byte = 1; byte <= UINT8_MAX; byte++) {
            bool control = byte < FIRST_PRINTED || byte == DELETE_BYTE;
            CHECK_EQ_I64(test, write_with(line, (char)byte) == 0u ? byte : 0, control ? byte : 0);
            CHECK(test, !control || text[0] == '\0');
        }
    }
}

static void t_a_control_byte_is_refused_when_reading(ctest_t *test) {
    static char changed[sizeof sample];
    for (size_t place = 0; place < sizeof sample - 1u; place++) {
        for (int32_t byte = 0; byte <= FIRST_PRINTED; byte++) {
            char value = byte == FIRST_PRINTED ? DELETE_BYTE : (char)byte;
            memcpy(changed, sample, sizeof changed);
            changed[place] = value;
            if (value != '\n') {
                CHECK(test, is_refused(changed, sizeof changed - 1u));
            }
        }
    }
}

static void t_another_text_is_refused(ctest_t *test) {
    static const char *const texts[] = {
        "boxorder 2\ncwd /\narg /\nend\n",
        "boxorder 10\ncwd /\narg /\nend\n",
        "cwd /\narg /\nend\n",
        "boxorder 1\narg /\nend\n",
        "boxorder 1\ncwd /\nend\n",
        "boxorder 1\ncwd /\ncwd /\narg /\nend\n",
        "boxorder 1\narg /\ncwd /\nend\n",
        "boxorder 1\ncwd /\narg /\nenv A=b\nend\n",
        "boxorder 1\ncwd /\nclear /\narg /\nend\n",
        "boxorder 1\ncwd /\nstop /\narg /\nend\n",
        "boxorder 1\ncwd /\narg /\n\nend\n",
        "boxorder 1\ncwd /\narg /\narg\nend\n",
        "boxorder 1\ncwd /\narg /\nend \n",
        "boxorder 1\ncwd /\narg /\nend\n\n",
        "boxorder 1\ncwd /\narg /\nend\nend\n",
        "boxorder 1\ncwd \narg /\nend\n",
        "boxorder 1\ncwd work\narg /\nend\n",
        "boxorder 1\ncwd /\narg tool\nend\n",
        "boxorder 1\ncwd /\narg /\nclear tool\nend\n",
        "boxorder 1\ncwd /\nenv A\narg /\nend\n",
        "boxorder 1\ncwd /\nenv =b\narg /\nend\n",
        "boxorder 1\ncwd /\nenv A=b\nenv \narg /\nend\n",
    };
    for (size_t place = 0; place < sizeof texts / sizeof texts[0]; place++) {
        CHECK_EQ_STR(test, is_refused(texts[place], strlen(texts[place])) ? "refused" : texts[place], "refused");
    }
}

static size_t write_changed(char **place, char *value) {
    begin_small();
    *place = value;
    return boxorder_write(text, &order);
}

static void t_an_order_that_could_not_be_read_is_not_written(ctest_t *test) {
    static char relative[] = "tool";
    static char nameless[] = "=b";
    CHECK(test, write_changed(&order.clear[0], NULL) > 0u);
    CHECK_EQ_U64(test, write_changed(&order.cwd, NULL), 0);
    CHECK_EQ_U64(test, write_changed(&order.cwd, relative), 0);
    CHECK_EQ_U64(test, write_changed(&order.arguments[0], NULL), 0);
    CHECK_EQ_U64(test, write_changed(&order.arguments[0], relative), 0);
    CHECK_EQ_U64(test, write_changed(&order.clear[0], relative), 0);
    CHECK_EQ_U64(test, write_changed(&order.environment[0], relative), 0);
    CHECK_EQ_U64(test, write_changed(&order.environment[0], nameless), 0);
}

static void t_file_names_are_these(ctest_t *test) {
    static const char *const names[] = {"c3-e2-a48213.order", "c3-e2-a48213.hold", "c3-e2-a48213.out", "c3-e2-a48213.err", "c3-e2-a48213.stop"};
    const attemptfile_key key = {48213, 3, 2};
    const attemptfile_key largest = {UINT64_MAX, UINT32_MAX, UINT32_MAX};
    const attemptfile_key none = {0, 1, 1};
    char name[BOXORDER_NAME_BYTES];
    attemptfile_key back;
    attemptfile_kind kind;
    for (boxorder_file file = BOXORDER_ORDER; file <= BOXORDER_STOP; file++) {
        CHECK(test, boxorder_name(name, &key, file));
        CHECK_EQ_STR(test, name, names[file]);
        CHECK(test, !attemptfile_name_read(core_str_from_cstr(name), &back, &kind));
    }
    CHECK(test, boxorder_name(name, &largest, BOXORDER_ORDER));
    CHECK_EQ_STR(test, name, "c4294967295-e4294967295-a18446744073709551615.order");
    CHECK_EQ_U64(test, strlen(name) + 1u, BOXORDER_NAME_BYTES);
    CHECK(test, !boxorder_name(name, &none, BOXORDER_ORDER));
    CHECK(test, !boxorder_name(name, &key, (boxorder_file)(BOXORDER_STOP + 1)));
}

CTEST_SUITE("boxorder", {"an_order_reads_back_equal", t_an_order_reads_back_equal},
            {"a_text_that_is_too_long_is_refused", t_a_text_that_is_too_long_is_refused},
            {"an_order_cut_at_any_byte_is_refused", t_an_order_cut_at_any_byte_is_refused},
            {"one_entry_too_many_is_refused", t_one_entry_too_many_is_refused},
            {"a_line_break_or_control_byte_is_refused", t_a_line_break_or_control_byte_is_refused},
            {"a_control_byte_is_refused_when_reading", t_a_control_byte_is_refused_when_reading},
            {"another_text_is_refused", t_another_text_is_refused},
            {"an_order_that_could_not_be_read_is_not_written", t_an_order_that_could_not_be_read_is_not_written},
            {"file_names_are_these", t_file_names_are_these})
