#include <string.h>

#include "lib/view/layoutwords/src/layoutwords_internal.h"

layoutwords_rc layoutwords_right(const layoutwords_screen *screen) {
    if (screen->owner == 0) return LAYOUTWORDS_STANDARD;
    return screen->person == screen->owner ? LAYOUTWORDS_CHANGED : LAYOUTWORDS_NOT_YOURS;
}

static layoutwords_rc check_wish(const layoutwords_screen *screen, const layoutwords_wish *wish, layoutwords_room *room) {
    if (wish->line_count == 0 || wish->line_count > LAYOUTWORDS_LINES_MAX) return LAYOUTWORDS_BAD_COUNT;
    if (layout_read(&room->before, layouthistory_text(screen->history)) != LAYOUT_OK) return LAYOUTWORDS_NO_SCREEN;
    return wish->base == screen->history->revision ? LAYOUTWORDS_CHANGED : LAYOUTWORDS_OLD;
}

static layoutwords_rc change_line(const layoutwords_screen *screen, core_str_t line, layoutwords_room *room, layoutwords_result *result) {
    if (!panels_can_take(screen->rows, screen->row_count, line)) return LAYOUTWORDS_NO_PANEL;
    result->reason = layout_change(&room->after, line, &room->work.spare);
    return result->reason != LAYOUT_OK ? LAYOUTWORDS_BAD_LINE : LAYOUTWORDS_CHANGED;
}

static void change_lines(const layoutwords_screen *screen, const layoutwords_wish *wish, layoutwords_room *room, layoutwords_result *result) {
    room->after = room->before;
    room->effective = 0;
    for (uint32_t index = 0; index < wish->line_count; index++) {
        room->work.tree = room->after;
        result->line = index + 1;
        result->outcome = change_line(screen, wish->lines[index], room, result);
        if (result->outcome != LAYOUTWORDS_CHANGED) return;
        if (memcmp(&room->after, &room->work.tree, sizeof room->after) != 0) room->effective |= 1u << index;
    }
    result->line = 0;
    if (memcmp(&room->after, &room->before, sizeof room->after) == 0) result->outcome = LAYOUTWORDS_SAME;
}

static bool only_opens(const layoutwords_wish *wish) {
    for (uint32_t index = 0; index < wish->line_count; index++) {
        if (!core_str_starts_with(wish->lines[index], core_str_from_cstr("open "))) return false;
    }
    return true;
}

static layout_rc open_tabs(layouthistory *history, const layoutwords_wish *wish, layoutwords_room *room) {
    layout_rc fault = LAYOUT_OK;
    for (uint32_t index = 0; index < wish->line_count && fault == LAYOUT_OK; index++) {
        layouthistory_wish line = {.change = wish->lines[index], .base = history->revision};
        fault = layouthistory_change(history, &line, &room->work);
    }
    return fault;
}

static void store(layouthistory *history, const layoutwords_wish *wish, layoutwords_room *room, layoutwords_result *result) {
    if (only_opens(wish)) {
        result->reason = open_tabs(history, wish, room);
    } else {
        result->reason = layouthistory_put(history, &room->after, wish->base, &room->work);
        result->step = result->reason == LAYOUT_OK;
    }
    if (result->reason != LAYOUT_OK) result->outcome = LAYOUTWORDS_BAD_LINE;
}

void layoutwords_change(const layoutwords_screen *screen, const layoutwords_wish *wish, layoutwords_room *room, layoutwords_result *result) {
    memset(result, 0, sizeof *result);
    result->outcome = layoutwords_right(screen);
    if (result->outcome != LAYOUTWORDS_CHANGED) return;
    result->outcome = check_wish(screen, wish, room);
    if (result->outcome == LAYOUTWORDS_BAD_COUNT) result->line = wish->line_count;
    if (result->outcome == LAYOUTWORDS_CHANGED) change_lines(screen, wish, room, result);
    if (result->outcome == LAYOUTWORDS_CHANGED) store(screen->history, wish, room, result);
    if (result->outcome == LAYOUTWORDS_CHANGED) layoutwords_find_moved(wish, room, result);
    result->revision = screen->history->revision;
}
