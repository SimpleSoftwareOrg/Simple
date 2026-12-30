#include "lib/view/layouthistory/layouthistory.h"

#include <stdbool.h>
#include <string.h>

#include "lib/base/core/buf.h"

static bool is_word(core_str_t change, const char *word) {
    return core_str_eq(change, core_str_from_cstr(word));
}

static layout_rc write_tree(layouthistory_room *room) {
    core_buf_t text;
    memset(room->text, 0, sizeof room->text);
    return core_buf_init(&text, room->text, sizeof room->text) && layout_write(&room->tree, &text) ? LAYOUT_OK : LAYOUT_LONG;
}

static layout_rc undo(layouthistory *history) {
    if (history->steps == 0) return LAYOUT_NO_STEP;
    memset(history->texts[history->steps], 0, sizeof history->texts[0]);
    history->steps--;
    history->revision++;
    return LAYOUT_OK;
}

static void keep(layouthistory *history, const char *text) {
    if (history->steps == LAYOUTHISTORY_STEPS_MAX) {
        memmove(history->texts[0], history->texts[1], LAYOUTHISTORY_STEPS_MAX * sizeof history->texts[0]);
        history->steps--;
    }
    history->steps++;
    memcpy(history->texts[history->steps], text, sizeof history->texts[0]);
    history->revision++;
}

static layout_rc change_text(const layouthistory *history, uint32_t step, core_str_t change, layouthistory_room *room) {
    layout_rc fault = layout_read(&room->tree, core_str_from_cstr(history->texts[step]));
    if (fault == LAYOUT_OK) fault = layout_change(&room->tree, change, &room->spare);
    return fault == LAYOUT_OK ? write_tree(room) : fault;
}

static layout_rc open_tab(layouthistory *history, core_str_t change, layouthistory_room *room) {
    layout_rc fault = change_text(history, history->steps, change, room);
    if (fault != LAYOUT_OK) return fault;
    for (uint32_t step = 0; step <= history->steps; step++) {
        if (change_text(history, step, change, room) == LAYOUT_OK) memcpy(history->texts[step], room->text, sizeof room->text);
    }
    history->revision++;
    return LAYOUT_OK;
}

layout_rc layouthistory_begin(layouthistory *history, core_str_t standard, layouthistory_room *room) {
    layout_rc fault = layout_read(&room->tree, standard);
    if (fault == LAYOUT_OK) fault = write_tree(room);
    memset(history, 0, sizeof *history);
    if (fault != LAYOUT_OK) return fault;
    memcpy(history->texts[0], room->text, sizeof room->text);
    memcpy(history->standard, room->text, sizeof room->text);
    history->revision = 1;
    return LAYOUT_OK;
}

core_str_t layouthistory_text(const layouthistory *history) {
    return core_str_from_cstr(history->texts[history->steps]);
}

layout_rc layouthistory_change(layouthistory *history, const layouthistory_wish *wish, layouthistory_room *room) {
    layout_rc fault;
    if (wish->base != history->revision) return LAYOUT_OLD;
    if (is_word(wish->change, "undo")) return undo(history);
    if (is_word(wish->change, "standard")) {
        keep(history, history->standard);
        return LAYOUT_OK;
    }
    if (core_str_starts_with(wish->change, core_str_from_cstr("open "))) return open_tab(history, wish->change, room);
    fault = change_text(history, history->steps, wish->change, room);
    if (fault == LAYOUT_OK) keep(history, room->text);
    return fault;
}

layout_rc layouthistory_put(layouthistory *history, const layout *tree, uint32_t base, layouthistory_room *room) {
    layout_rc fault;
    if (base != history->revision) return LAYOUT_OLD;
    room->tree = *tree;
    fault = write_tree(room);
    if (fault == LAYOUT_OK) keep(history, room->text);
    return fault;
}
