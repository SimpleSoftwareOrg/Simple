#include <string.h>

#include "lib/view/layoutwords/src/layoutwords_internal.h"

typedef struct layoutwords_example {
    const char *line;
    const char *meaning;
} layoutwords_example;

static const layoutwords_example examples[] = {
    {"move cost side left", "to a side: left, right or bottom"},
    {"move cost into runs 0", "into the group of runs, at this place, counted from 0"},
    {"move cost left runs", "beside runs, both visible: left, right, top or bottom; with . in place of runs beside everything"},
    {"add cost", "a closed panel comes; it takes the same places as move"},
    {"close cost", "the panel goes; it can be added again"},
    {"share 1 700",
     "of the two parts beside bar 1 the first gets 700 of 1000 of their room; bar 1 is the first comma between two parts"},
    {"side left 320", "the size of a side, 160 to 960"},
    {"side left fold", "a side is hidden and kept; unfold shows it"},
    {"tiles cost", "the group of cost becomes tiles that are all visible; tabs cost turns it back"},
    {"tile cost 2", "the width of a tile, 1 to 4"},
    {"open alarms", "this tab is in front; the person cannot undo it"},
    {"phone alarms 0", "the first panel on a narrow screen; with - it leaves that order"},
};

enum { EXAMPLES = sizeof examples / sizeof examples[0] };

void layoutwords_put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

const char *layoutwords_title(const layoutwords_screen *screen, const char *name) {
    for (uint32_t row = 0; row < screen->row_count; row++) {
        if (strcmp(screen->rows[row].name, name) == 0) return screen->rows[row].title;
    }
    return name;
}

void layoutwords_put_place(core_buf_t *text, const layouthistory *history) {
    layoutwords_put(text, "revision ");
    core_buf_put_u64(text, history->revision);
    layoutwords_put(text, "\nlayout ");
    core_buf_put_str(text, layouthistory_text(history));
    layoutwords_put(text, "\n");
}

static void put_panel(core_buf_t *text, const layoutwords_screen *screen, const char *name, uint32_t count) {
    if (count > 0) layoutwords_put(text, ", ");
    layoutwords_put(text, name);
    layoutwords_put(text, " \"");
    layoutwords_put(text, layoutwords_title(screen, name));
    layoutwords_put(text, "\"");
}

void layoutwords_put_lists(core_buf_t *text, const layoutwords_screen *screen, const layout *tree) {
    uint32_t closed = 0;
    layoutwords_put(text, "open: ");
    for (uint32_t panel = 0; panel < tree->panel_count; panel++) put_panel(text, screen, tree->panels[panel].name, panel);
    layoutwords_put(text, "\nclosed: ");
    for (uint32_t row = 0; row < screen->row_count; row++) {
        if (layoutwords_find(tree, screen->rows[row].name) < tree->panel_count) continue;
        put_panel(text, screen, screen->rows[row].name, closed);
        closed++;
    }
    layoutwords_put(text, closed == 0 ? "none\n" : "\n");
}

static void put_examples(core_buf_t *text) {
    layoutwords_put(text, "You can send 1 to 8 lines with this revision. All are done or none. Examples:\n");
    for (uint32_t index = 0; index < EXAMPLES; index++) {
        layoutwords_put(text, examples[index].line);
        layoutwords_put(text, ": ");
        layoutwords_put(text, examples[index].meaning);
        layoutwords_put(text, "\n");
    }
}

bool layoutwords_show(const layoutwords_screen *screen, layoutwords_room *room, core_buf_t *text) {
    layoutwords_rc right = layoutwords_right(screen);
    if (right != LAYOUTWORDS_NOT_YOURS && layout_read(&room->before, layouthistory_text(screen->history)) != LAYOUT_OK) {
        right = LAYOUTWORDS_NO_SCREEN;
    }
    if (right == LAYOUTWORDS_CHANGED || right == LAYOUTWORDS_STANDARD) {
        layoutwords_put_place(text, screen->history);
        layoutwords_put_lists(text, screen, &room->before);
        put_examples(text);
    }
    if (right != LAYOUTWORDS_CHANGED) layoutwords_put_refusal(text, right);
    return !core_buf_overflow(text);
}
