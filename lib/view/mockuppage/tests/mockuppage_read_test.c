#include "ctest/ctest.h"
#include "lib/view/mockuppage/tests/mockuppage_kit.h"

enum { READ_LINE_BYTES = 4096 };

typedef struct read_row {
    const char *action;
    const char *context;
    mockuppage_pressed kind;
    uint8_t reserved[4];
} read_row;

static char read_bytes[READ_LINE_BYTES];
static a2ui_scratch_t read_scratch;
static a2ui_in_event_t read_event;
static mockuppage_press_room read_room;

static mockuppage_pressed read_press(const char *action, const char *context, mockuppage_press *press) {
    core_buf_t line;
    if (!core_buf_init(&line, read_bytes, sizeof read_bytes)) return MOCKUPPAGE_NO_PRESS;
    core_buf_put_str(&line, core_str_from_cstr("{\"version\":\"1.0\",\"action\":{\"name\":\""));
    core_buf_put_str(&line, core_str_from_cstr(action));
    core_buf_put_str(&line, core_str_from_cstr("\",\"surfaceId\":\"wall\",\"sourceComponentId\":\"m2_pay\","
                                               "\"timestamp\":\"2030-01-01T00:00:00Z\",\"context\":"));
    core_buf_put_str(&line, core_str_from_cstr(context));
    core_buf_put_str(&line, core_str_from_cstr("}}"));
    if (!a2ui_decode_line(&read_scratch, core_buf_str(&line), &read_event)) return MOCKUPPAGE_NO_PRESS;
    return mockuppage_read(&read_event, core_buf_str(&line), &read_room, press);
}

static void read_all(ctest_t *test, const read_row *rows, size_t count) {
    mockuppage_press press = {0};
    for (size_t row = 0; row < count; row++) {
        CHECK_EQ_I64(test, read_press(rows[row].action, rows[row].context, &press), rows[row].kind);
        CHECK_EQ_I64(test, press.kind, rows[row].kind);
    }
}

static void t_every_press_has_its_kind(ctest_t *test) {
    static const read_row rows[] = {
        {.action = "mockuppage.look", .context = "{\"view\":\"pair 1\"}", .kind = MOCKUPPAGE_PRESS_LOOK},
        {.action = "mock.tap", .context = "{\"screen\":\"cart\",\"part\":\"m1_pay\"}", .kind = MOCKUPPAGE_PRESS_TAP},
        {.action = "mockuppage.place", .context = "{\"place\":\"0 1000\",\"screen\":\"cart\"}", .kind = MOCKUPPAGE_PRESS_PLACE},
        {.action = "mockuppage.keep", .context = "{\"text\":\"a\",\"number\":4294967295}", .kind = MOCKUPPAGE_PRESS_KEEP},
        {.action = "mockuppage.leave", .context = "{}", .kind = MOCKUPPAGE_PRESS_LEAVE},
        {.action = "mockuppage.drop", .context = "{\"number\":1}", .kind = MOCKUPPAGE_PRESS_DROP},
        {.action = "mockuppage.other", .context = "{}"},
        {.action = "mockuppage.look", .context = "{}"},
        {.action = "mock.tap", .context = "{\"part\":\"m1_pay\"}"},
        {.action = "mockuppage.keep", .context = "{\"text\":\"a\"}"},
        {.action = "mockuppage.keep", .context = "{\"text\":{\"a\":1},\"number\":1}"},
        {.action = "mockuppage.drop", .context = "{\"number\":4294967296}"},
        {.action = "mockuppage.drop", .context = "{\"number\":\"1\"}"},
    };
    read_all(test, rows, sizeof rows / sizeof *rows);
}

static void t_a_place_is_two_whole_numbers(ctest_t *test) {
    static const read_row rows[] = {
        {.action = "mockuppage.place", .context = "{\"place\":\"\",\"screen\":\"cart\"}"},
        {.action = "mockuppage.place", .context = "{\"place\":\"500\",\"screen\":\"cart\"}"},
        {.action = "mockuppage.place", .context = "{\"place\":\"500 1001\",\"screen\":\"cart\"}"},
        {.action = "mockuppage.place", .context = "{\"place\":\"-1 5\",\"screen\":\"cart\"}"},
        {.action = "mockuppage.place", .context = "{\"place\":\"05 5\",\"screen\":\"cart\"}"},
        {.action = "mockuppage.place", .context = "{\"place\":\"5 5 5\",\"screen\":\"cart\"}"},
        {.action = "mockuppage.place", .context = "{\"place\":\"5 99999\",\"screen\":\"cart\"}"},
        {.action = "mockuppage.place", .context = "{\"place\":\"5 5\"}"},
    };
    read_all(test, rows, sizeof rows / sizeof *rows);
}

static void t_a_press_carries_its_words(ctest_t *test) {
    mockuppage_press press = {0};
    CHECK_EQ_I64(test, read_press("mockuppage.place", "{\"place\":\"500 80\",\"screen\":\"cart\"}", &press), MOCKUPPAGE_PRESS_PLACE);
    CHECK_EQ_U64(test, press.place.across, 500);
    CHECK_EQ_U64(test, press.place.down, 80);
    CHECK(test, core_str_eq(press.source, core_str_from_cstr("m2_pay")));
    CHECK(test, core_str_eq(press.screen, core_str_from_cstr("cart")));
    CHECK_EQ_I64(test, read_press("mock.tap", "{\"screen\":\"cart\",\"part\":\"m1_pay\"}", &press), MOCKUPPAGE_PRESS_TAP);
    CHECK(test, core_str_eq(press.source, core_str_from_cstr("m1_pay")));
    CHECK_EQ_I64(test, read_press("mockuppage.keep", "{\"text\":\"T\\u006fo\",\"number\":7}", &press), MOCKUPPAGE_PRESS_KEEP);
    CHECK(test, core_str_eq(press.text, core_str_from_cstr("Too")));
    CHECK_EQ_U64(test, press.number, 7);
}

CTEST_SUITE("mockuppage_read",
            {"every_press_has_its_kind", t_every_press_has_its_kind},
            {"a_place_is_two_whole_numbers", t_a_place_is_two_whole_numbers},
            {"a_press_carries_its_words", t_a_press_carries_its_words})
