#include "ctest/ctest.h"
#include "lib/view/shell/tests/shell_kit.h"

enum { READ_LINE_BYTES = 4096 };

typedef struct read_row {
    const char *action;
    const char *context;
    shell_pressed kind;
    uint8_t reserved[4];
} read_row;

static char read_bytes[READ_LINE_BYTES];
static a2ui_scratch_t read_scratch;
static a2ui_in_event_t read_event;
static shell_press_room read_room;

static shell_pressed read_press(const char *action, const char *context, shell_press *press) {
    core_buf_t line;
    if (!core_buf_init(&line, read_bytes, sizeof read_bytes)) return SHELL_NO_PRESS;
    core_buf_put_str(&line, core_str_from_cstr("{\"version\":\"1.0\",\"action\":{\"name\":\""));
    core_buf_put_str(&line, core_str_from_cstr(action));
    core_buf_put_str(&line, core_str_from_cstr("\",\"surfaceId\":\"wall\",\"sourceComponentId\":\"a\",\"timestamp\":\"2030-01-01T00:00:00Z\",\"context\":"));
    core_buf_put_str(&line, core_str_from_cstr(context));
    core_buf_put_str(&line, core_str_from_cstr("}}"));
    if (!a2ui_decode_line(&read_scratch, core_buf_str(&line), &read_event)) return SHELL_NO_PRESS;
    return shell_read(&read_event, core_buf_str(&line), &read_room, press);
}

static void t_every_press_has_its_kind(ctest_t *test) {
    static const read_row rows[] = {
        {.action = "layout.change", .context = "{\"change\":\"undo\",\"base\":7}", .kind = SHELL_PRESS_CHANGE},
        {.action = "shell.change", .context = "{\"change\":\"screen new\",\"name\":\"Runs\",\"base\":4294967295}", .kind = SHELL_PRESS_CHANGE},
        {.action = "shell.entry", .context = "{\"name\":\"runs\"}", .kind = SHELL_PRESS_ENTRY},
        {.action = "shell.figure", .context = "{\"name\":\"cost\"}", .kind = SHELL_PRESS_FIGURE},
        {.action = "shell.main", .context = "{}", .kind = SHELL_PRESS_MAIN},
        {.action = "shell.find", .context = "{}", .kind = SHELL_PRESS_FIND},
        {.action = "shell.stop", .context = "{}", .kind = SHELL_PRESS_STOP},
        {.action = "shell.nothing", .context = "{}"},
        {.action = "shell.Stop", .context = "{}"},
        {.action = "shell.change", .context = "{\"change\":\"undo\"}"},
        {.action = "shell.change", .context = "{\"base\":7}"},
        {.action = "shell.change", .context = "{\"change\":\"undo\",\"base\":4294967296}"},
        {.action = "shell.change", .context = "{\"change\":\"undo\",\"base\":-1}"},
        {.action = "shell.change", .context = "{\"change\":{\"a\":1},\"base\":7}"},
        {.action = "shell.entry", .context = "{}"},
        {.action = "shell.entry", .context = "{\"name\":\"Runs\"}"},
        {.action = "shell.figure", .context = "{\"name\":7}"},
    };
    shell_press press = {0};
    for (size_t row = 0; row < sizeof rows / sizeof *rows; row++) {
        CHECK_EQ_I64(test, read_press(rows[row].action, rows[row].context, &press), rows[row].kind);
        CHECK_EQ_I64(test, press.kind, rows[row].kind);
    }
}

static void t_a_press_carries_its_words(ctest_t *test) {
    shell_press press = {0};
    CHECK_EQ_I64(test, read_press("shell.change", "{\"change\":\"screen name\",\"name\":\"N\\u0069ght\",\"base\":7}", &press), SHELL_PRESS_CHANGE);
    CHECK_EQ_U64(test, press.base, 7);
    CHECK(test, core_str_eq(press.change, core_str_from_cstr("screen name")));
    CHECK(test, core_str_eq(press.name, core_str_from_cstr("Night")));
    CHECK_EQ_I64(test, read_press("shell.figure", "{\"name\":\"cost\"}", &press), SHELL_PRESS_FIGURE);
    CHECK(test, core_str_eq(press.name, core_str_from_cstr("cost")));
}

CTEST_SUITE("shell_read",
            {"every_press_has_its_kind", t_every_press_has_its_kind},
            {"a_press_carries_its_words", t_a_press_carries_its_words})
