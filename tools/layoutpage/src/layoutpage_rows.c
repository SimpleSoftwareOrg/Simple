#include "tools/layoutpage/layoutpage.h"

typedef struct words {
    const char *first;
    const char *second;
} words;

static uint32_t draw_list(panels_pen *pen, const char *rows, uint32_t count) {
    panels_part(pen, "", "List");
    panels_list(pen, "rows", "row");
    panels_part(pen, "row", "Card");
    panels_child(pen, "words");
    panels_part(pen, "words", "Text");
    panels_prop(pen, "text", "{\"@path\":\"words\"}");
    panels_data(pen, "rows", core_str_from_cstr(rows));
    return 1 + 2 * count;
}

static uint32_t draw_words(panels_pen *pen, const words *lines) {
    panels_part(pen, "", "Column");
    panels_children(pen, "first second");
    panels_part(pen, "first", "Text");
    panels_text(pen, "text", core_str_from_cstr(lines->first));
    panels_part(pen, "second", "Text");
    panels_text(pen, "text", core_str_from_cstr(lines->second));
    return 3;
}

static uint32_t draw_runs(panels_pen *pen, const void *context) {
    (void)context;
    return draw_list(pen, "[{\"words\":\"Run 3: at work\"},{\"words\":\"Run 2: done\"},{\"words\":\"Run 1: done\"}]", 3);
}

static uint32_t draw_alarms(panels_pen *pen, const void *context) {
    (void)context;
    return draw_list(pen, "[{\"words\":\"Machine b does not answer\"}]", 1);
}

static uint32_t draw_machines(panels_pen *pen, const void *context) {
    (void)context;
    return draw_list(pen, "[{\"words\":\"Machine a: 40 of 100\"},{\"words\":\"Machine b: unknown\"}]", 2);
}

static uint32_t draw_cost(panels_pen *pen, const void *context) {
    static const words lines = {"Today: 12", "This month: 340"};
    (void)context;
    return draw_words(pen, &lines);
}

static uint32_t draw_plan(panels_pen *pen, const void *context) {
    static const words lines = {"Next: paint the fence", "Then: water the garden"};
    (void)context;
    return draw_words(pen, &lines);
}

static uint32_t draw_notes(panels_pen *pen, const void *context) {
    static const words lines = {"The key hangs by the door.", "The kettle is new."};
    (void)context;
    return draw_words(pen, &lines);
}

const panels_row layoutpage_rows[] = {
    {.name = "runs", .title = "Runs", .draw = draw_runs, .parts_max = 60, .scrolls = true},
    {.name = "alarms", .title = "Alarms", .draw = draw_alarms, .parts_max = 60, .scrolls = true},
    {.name = "machines", .title = "Machines", .draw = draw_machines, .parts_max = 60, .scrolls = true},
    {.name = "cost", .title = "Cost", .draw = draw_cost, .parts_max = 10},
    {.name = "plan", .title = "Plan", .draw = draw_plan, .parts_max = 10},
    {.name = "notes", .title = "Notes", .draw = draw_notes, .parts_max = 10},
};

const uint32_t layoutpage_row_count = sizeof layoutpage_rows / sizeof layoutpage_rows[0];
