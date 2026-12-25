#include "lib/view/marks/tests/marks_kit.h"

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/marks/marks.h"

enum { KIT_NAMES = 512, KIT_ACROSS = 404, KIT_DOWN = 825 };

const marks_kit_row marks_kit_rows[MARKS_KIT_PAGE] = {
    {.name = "page", .kind = "Column", .width = MARKS_KIT_WIDE, .height = MARKS_KIT_HIGH},
    {.name = "card", .kind = "Card", .left = 16, .top = 560, .width = 358, .height = 220},
    {.name = "sum", .kind = "Text", .label = "Sum 12.00", .left = 32, .top = 576, .width = 326, .height = 24},
    {.name = "pay", .kind = "Button", .label = "Pay now", .left = 32, .top = 700, .width = 326, .height = 48},
    {.name = "pay_label", .kind = "Text", .label = "Pay now", .left = 155, .top = 714, .width = 80, .height = 20},
    {.name = "gone", .kind = "Text", .left = 40, .top = 710, .height = 20},
    {.name = "foot", .kind = "Text", .label = "Demo", .top = 820, .width = MARKS_KIT_WIDE, .height = 24}};

static marks_box g_boxes[MARKS_BOXES_MAX];
static marks_parts g_found;
static marks_parts g_pressed;
static char g_names[KIT_NAMES];
static char g_line[MARKS_LINE_MAX + 1];

marks_part marks_kit_part(const char *name, const char *kind, const char *label) {
    return (marks_part){.name = core_str_from_cstr(name), .kind = core_str_from_cstr(kind), .label = core_str_from_cstr(label)};
}

marks_picture marks_kit_draw(const marks_kit_row *rows, uint32_t count, uint32_t width, uint32_t height) {
    for (uint32_t index = 0; index < count; index++) {
        const marks_kit_row *row = &rows[index];
        marks_box *box = &g_boxes[index];
        box->part = marks_kit_part(row->name, row->kind, row->label);
        box->left = row->left;
        box->top = row->top;
        box->width = row->width;
        box->height = row->height;
    }
    return (marks_picture){.boxes = g_boxes, .count = count, .width = width, .height = height};
}

marks_picture marks_kit_page(void) { return marks_kit_draw(marks_kit_rows, MARKS_KIT_PAGE, MARKS_KIT_WIDE, MARKS_KIT_HIGH); }

const char *marks_kit_names(const marks_parts *parts) {
    core_buf_t names;
    if (!core_buf_init(&names, g_names, sizeof g_names)) return "no room";
    if (parts->beside) core_buf_put_str(&names, core_str_from_cstr("beside "));
    for (uint32_t index = 0; index < parts->count; index++) {
        if (index != 0) core_buf_put_char(&names, ' ');
        core_buf_put_str(&names, parts->rows[index].name);
    }
    return core_buf_cstr(&names);
}

const char *marks_kit_found(marks_picture picture, uint32_t across, uint32_t down) {
    const marks_place place = {.across = across, .down = down};
    return marks_find(&picture, &place, &g_found) ? marks_kit_names(&g_found) : "nothing";
}

marks_press marks_kit_press(void) {
    g_pressed.rows[0] = marks_kit_part("pay", "Button", "Pay now");
    g_pressed.count = 1;
    return (marks_press){.screen = core_str_from_cstr("checkout"),
                         .text = core_str_from_cstr("too small"),
                         .parts = &g_pressed,
                         .place = {.across = KIT_ACROSS, .down = KIT_DOWN},
                         .variant = 1,
                         .width = MARKS_KIT_WIDE};
}

const char *marks_kit_line(const marks_mark *mark) {
    core_buf_t line;
    if (!core_buf_init(&line, g_line, sizeof g_line)) return "no room";
    return marks_text(mark, &line) ? core_buf_cstr(&line) : "too long";
}
