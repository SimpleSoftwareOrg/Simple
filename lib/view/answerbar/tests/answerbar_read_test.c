#include "ctest/ctest.h"
#include "lib/view/answerbar/tests/answerbar_page_kit.h"

typedef struct read_row {
    const char *name;
    const char *source;
    const char *context;
} read_row;

static answerbar_press read_press;

static bool read_line(const read_row *row) {
    static char room[ANSWERBAR_PAGE_VALUE];
    const char *const parts[] = {"{\"version\":\"1.0\",\"action\":{\"name\":\"", row->name, "\",\"surfaceId\":\"main\",\"sourceComponentId\":\"", row->source,
                                 "\",\"timestamp\":\"2026-01-01T00:00:00.000Z\"", row->context, "}}"};
    core_buf_t line;
    if (!core_buf_init(&line, room, sizeof room)) return false;
    for (uint32_t index = 0; index < sizeof parts / sizeof *parts; index++) core_buf_put_str(&line, core_str_from_cstr(parts[index]));
    return answerbar_page_press(core_buf_cstr(&line), &read_press);
}

static void t_a_whole_press_is_read(ctest_t *test) {
    read_row give = {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.120\"}"};
    read_row choose = {"answerbar.choose", "answerbar_choose_4", ",\"context\": { \"shown\" : \"000102030405060708090a0b0c0d0eff.4.0\" } "};
    CHECK(test, read_line(&give));
    CHECK(test, read_press.gives);
    CHECK_EQ_U64(test, read_press.slot, 2);
    CHECK_EQ_U64(test, read_press.remarks, 120);
    for (uint32_t index = 0; index < 15; index++) CHECK_EQ_U64(test, read_press.number.bytes[index], index);
    CHECK_EQ_U64(test, read_press.number.bytes[15], 255);
    CHECK(test, read_line(&choose));
    CHECK(test, !read_press.gives);
    CHECK_EQ_U64(test, read_press.slot, 4);
    CHECK_EQ_U64(test, read_press.remarks, 0);
}

static void t_anything_else_is_no_press(ctest_t *test) {
    static const read_row rows[] = {
        {"answerbar.give", "answerbar_main", ""},
        {"answerbar.give", "answerbar_main", ",\"context\":{}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":7}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"\"}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"seen\":\"000102030405060708090a0b0c0d0eff.2.0\"}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.\"}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.01\"}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.1x\"}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.1000\"}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.a.0\"}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2-0\"}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff-2.0\"}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090A0B0C0D0EFF.2.0\"}"},
        {"answerbar.give", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.0\",\"more\":1}"},
        {"answerbar.give", "answerbar_choose_2", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.0\"}"},
        {"answerbar.choose", "answerbar_main", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.0\"}"},
        {"answerbar.choose", "answerbar_choose_3", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.0\"}"},
        {"answerbar.choose", "answerbar_choose_22", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.0\"}"},
        {"mock.tap", "answerbar_choose_2", ",\"context\":{\"shown\":\"000102030405060708090a0b0c0d0eff.2.0\"}"},
    };
    for (uint32_t index = 0; index < sizeof rows / sizeof *rows; index++) {
        read_press = (answerbar_press){.slot = 3, .gives = true};
        CHECK(test, !read_line(&rows[index]));
        CHECK(test, read_press.slot == 0 && !read_press.gives);
    }
}

CTEST_SUITE("answerbar_read", {"a_whole_press_is_read", t_a_whole_press_is_read}, {"anything_else_is_no_press", t_anything_else_is_no_press})
