#include "lib/view/layoutwords/tests/layoutwords_kit.h"

#include <string.h>

enum { LINES_MAX = 16, NAMES_ROOM = 1024 };

const char layoutwords_kit_layout[] = "left(280:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines))";

const panels_row layoutwords_kit_rows[LAYOUTWORDS_KIT_ROWS] = {
    {.name = "runs", .title = "Runs"}, {.name = "alarms", .title = "Alarms"}, {.name = "log", .title = "Log"},   {.name = "machines", .title = "Machines"},
    {.name = "cost", .title = "Cost"}, {.name = "queue", .title = "Queue"},   {.name = "left", .title = "Left"},
};

static layouthistory g_history;
static layouthistory g_remembered;
static layouthistory_room g_work;
static layoutwords_screen g_screen;
static layoutwords_room g_room;
static layoutwords_result g_result;

layout_rc layoutwords_kit_begin(const char *layout) {
    memset(&g_room, 0, sizeof g_room);
    memset(&g_result, 0xa5, sizeof g_result);
    g_screen = (layoutwords_screen){.rows = layoutwords_kit_rows,
                                    .history = &g_history,
                                    .row_count = LAYOUTWORDS_KIT_ROWS,
                                    .owner = LAYOUTWORDS_KIT_OWNER,
                                    .person = LAYOUTWORDS_KIT_OWNER};
    return layouthistory_begin(&g_history, core_str_from_cstr(layout), &g_work);
}

void layoutwords_kit_use(const panels_row *rows, uint32_t row_count) {
    g_screen.rows = rows;
    g_screen.row_count = row_count;
}

layoutwords_screen *layoutwords_kit_screen(void) {
    return &g_screen;
}

layoutwords_room *layoutwords_kit_room(void) {
    return &g_room;
}

const layoutwords_result *layoutwords_kit_result(void) {
    return &g_result;
}

layoutwords_rc layoutwords_kit_ask_from(uint32_t base, const char *lines) {
    core_str_t parts[LINES_MAX];
    core_str_t rest = core_str_from_cstr(lines);
    layoutwords_wish wish = {.lines = parts, .base = base};
    bool more = rest.len > 0;
    while (more && wish.line_count < LINES_MAX) {
        more = core_str_split_once(rest, core_str_from_cstr(";"), &parts[wish.line_count], &rest);
        wish.line_count++;
    }
    layoutwords_change(&g_screen, &wish, &g_room, &g_result);
    return g_result.outcome;
}

layoutwords_rc layoutwords_kit_ask(const char *lines) {
    return layoutwords_kit_ask_from(g_history.revision, lines);
}

layoutwords_rc layoutwords_kit_ask_line(core_str_t line) {
    layoutwords_wish wish = {.lines = &line, .line_count = 1, .base = g_history.revision};
    layoutwords_change(&g_screen, &wish, &g_room, &g_result);
    return g_result.outcome;
}

layout_rc layoutwords_kit_press(const char *change) {
    layouthistory_wish wish = {.change = core_str_from_cstr(change), .base = g_history.revision};
    return layouthistory_change(&g_history, &wish, &g_work);
}

const char *layoutwords_kit_text(void) {
    return layouthistory_text(&g_history).ptr;
}

const char *layoutwords_kit_show(void) {
    static char bytes[LAYOUTWORDS_SHOW_ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return "no room";
    return layoutwords_show(&g_screen, &g_room, &text) ? core_buf_cstr(&text) : "too long";
}

const char *layoutwords_kit_answer(void) {
    static char bytes[LAYOUTWORDS_ANSWER_ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return "no room";
    return layoutwords_answer(&g_screen, &g_result, &g_room, &text) ? core_buf_cstr(&text) : "too long";
}

const char *layoutwords_kit_note(void) {
    static char bytes[NAMES_ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return "no room";
    if (layoutwords_note(&g_screen, &g_result, &text)) return core_buf_cstr(&text);
    return core_buf_len(&text) == 0 ? "no note" : "half a note";
}

const char *layoutwords_kit_moved(void) {
    static char bytes[NAMES_ROOM];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return "no room";
    for (uint32_t index = 0; index < g_result.count; index++) {
        if (index > 0) core_buf_put_char(&text, ' ');
        core_buf_put_str(&text, core_str_from_cstr(g_result.moved[index].name));
    }
    return core_buf_cstr(&text);
}

bool layoutwords_kit_says(const char *text, const char *line) {
    core_str_t rest = core_str_from_cstr(text);
    core_str_t head;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &head, &rest)) {
        if (core_str_eq(head, core_str_from_cstr(line))) return true;
    }
    return false;
}

void layoutwords_kit_remember(void) {
    g_remembered = g_history;
}

bool layoutwords_kit_is_as_remembered(void) {
    return memcmp(&g_history, &g_remembered, sizeof g_history) == 0;
}
