#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/shell/src/shell_internal.h"

enum { NUMBER_BYTES = sizeof " 2" - 1, FIRST_FREE_NUMBER = 2 };

static core_str_t screens_name(const shell_screens *screens, uint32_t index) {
    return shell_str(screens->rows[index].name);
}

static void screens_copy(char *room, size_t size, core_str_t text) {
    memset(room, 0, size);
    memcpy(room, text.ptr, text.len);
}

static bool screens_has_name(const shell_screens *screens, core_str_t name) {
    for (uint32_t index = 0; index < screens->count; index++) {
        if (core_str_eq(screens_name(screens, index), name)) return true;
    }
    return false;
}

static size_t screens_step_back(core_str_t start, size_t head) {
    while (head > 0 && ((unsigned char)start.ptr[head] & ~UTF8_CONTINUATION_MASK) == UTF8_CONTINUATION) head--;
    return head;
}

static core_str_t screens_cut_name(core_str_t start) {
    size_t head = start.len > SHELL_NAME_MAX - NUMBER_BYTES ? screens_step_back(start, SHELL_NAME_MAX - NUMBER_BYTES) : start.len;
    core_str_t cut = core_str_trim((core_str_t){.ptr = start.ptr, .len = head});
    while (head > 0 && !shell_is_name(cut)) {
        head = screens_step_back(start, head - 1);
        cut = core_str_trim((core_str_t){.ptr = start.ptr, .len = head});
    }
    return cut;
}

static void screens_free_name(const shell_screens *screens, core_str_t start, char *room) {
    core_str_t head = screens_cut_name(start);
    core_buf_t name;
    for (uint32_t number = FIRST_FREE_NUMBER; number <= SHELL_SCREENS_MAX + 1; number++) {
        if (!core_buf_init(&name, room, SHELL_NAME_MAX + 1)) return;
        core_buf_put_str(&name, head);
        core_buf_put_char(&name, ' ');
        core_buf_put_u64(&name, number);
        if (!screens_has_name(screens, core_buf_str(&name))) return;
    }
}

static shell_rc screens_add(shell_screens *screens, core_str_t text, core_str_t start, shell_room *room) {
    const shell_screen *from = &screens->rows[screens->open];
    shell_screen *screen = &screens->rows[screens->count];
    char name[SHELL_NAME_MAX + 4] = {0};
    if (screens->count == SHELL_SCREENS_MAX) return SHELL_FULL;
    screens_free_name(screens, start, name);
    memset(screen, 0, sizeof *screen);
    if (layouthistory_begin(&screen->history, text, &room->changing) != LAYOUT_OK) return SHELL_REFUSED;
    memcpy(screen->history.standard, from->history.standard, sizeof screen->history.standard);
    memcpy(screen->name, name, sizeof name);
    screen->own = !core_str_eq(layouthistory_text(&screen->history), shell_str(screen->history.standard));
    screen->began_own = screen->own;
    screens->open = screens->count;
    screens->count++;
    return SHELL_DONE;
}

static shell_rc screens_rename(shell_screens *screens, core_str_t name) {
    shell_screen *screen = &screens->rows[screens->open];
    if (!shell_is_name(name)) return SHELL_BAD_NAME;
    if (screens_has_name(screens, name)) return SHELL_TAKEN;
    screens_copy(screen->name, sizeof screen->name, name);
    return SHELL_DONE;
}

static void screens_say(shell_screens *screens, shell_said said, core_str_t line) {
    screens->said = said;
    screens_copy(screens->said_line, sizeof screens->said_line, line);
}

static shell_rc screens_close(shell_screens *screens) {
    uint32_t place = screens->open;
    if (screens->count == 1) return SHELL_LAST;
    memcpy(&screens->closed, &screens->rows[place], sizeof screens->closed);
    screens->count--;
    memmove(&screens->rows[place], &screens->rows[place + 1], (screens->count - place) * sizeof *screens->rows);
    memset(&screens->rows[screens->count], 0, sizeof *screens->rows);
    if (screens->open == screens->count) screens->open--;
    screens_say(screens, SHELL_SAID_CLOSED, shell_str(screens->closed.name));
    return SHELL_DONE;
}

static shell_rc screens_reopen(shell_screens *screens) {
    uint32_t place = screens->closed_at - 1;
    memmove(&screens->rows[place + 1], &screens->rows[place], (screens->count - place) * sizeof *screens->rows);
    memcpy(&screens->rows[place], &screens->closed, sizeof screens->closed);
    screens->count++;
    screens->open = place;
    screens_say(screens, SHELL_SAID_BACK, shell_str(screens->closed.name));
    memset(&screens->closed, 0, sizeof screens->closed);
    return SHELL_DONE;
}

static shell_rc screens_open(shell_screens *screens, core_str_t number) {
    unsigned char digit;
    uint32_t place;
    if (number.len != 1) return SHELL_REFUSED;
    digit = (unsigned char)number.ptr[0];
    if (digit < (unsigned char)'1' || digit > (unsigned char)'0' + SHELL_SCREENS_MAX) return SHELL_REFUSED;
    place = (uint32_t)digit - (uint32_t)(unsigned char)'1';
    if (place >= screens->count || place == screens->open) return SHELL_REFUSED;
    screens->open = place;
    return SHELL_DONE;
}

static shell_rc screens_arrange(shell_screens *screens, core_str_t line, const shell_wish *wish, shell_room *room) {
    const shell_screen *screen = &screens->rows[screens->open];
    uint32_t place = screens->open;
    shell_rc told = SHELL_REFUSED;
    if (shell_is(line, "new")) told = screens_add(screens, shell_str(screen->history.standard), shell_str("Screen"), room);
    if (shell_is(line, "copy")) told = screens_add(screens, layouthistory_text(&screen->history), shell_str(screen->name), room);
    if (shell_is(line, "name")) told = screens_rename(screens, wish->name);
    if (shell_is(line, "close")) told = screens_close(screens);
    if (told != SHELL_DONE) return told;
    screens->closed_at = shell_is(line, "close") ? place + 1 : 0;
    screens->arranged = true;
    return SHELL_DONE;
}

static void screens_keep_line(shell_screen *screen, core_str_t line, uint32_t before) {
    if (before == LAYOUTHISTORY_STEPS_MAX) {
        memmove(screen->lines[0], screen->lines[1], (LAYOUTHISTORY_STEPS_MAX - 1) * sizeof screen->lines[0]);
        screen->began_own = true;
        before--;
    }
    screens_copy(screen->lines[before], sizeof screen->lines[before], line);
}

static void screens_after(shell_screens *screens, core_str_t line, uint32_t before) {
    shell_screen *screen = &screens->rows[screens->open];
    if (shell_is(line, "undo")) {
        screens_say(screens, SHELL_SAID_UNDONE, shell_str(screen->lines[before - 1]));
        memset(screen->lines[before - 1], 0, sizeof screen->lines[0]);
    } else {
        screens_keep_line(screen, line, before);
        if (shell_is(line, "standard")) screens_say(screens, SHELL_SAID_STANDARD, shell_str(""));
    }
    screen->own = !core_str_eq(layouthistory_text(&screen->history), shell_str(screen->history.standard));
    if (screen->history.steps == 0) screen->own = screen->began_own;
    screen->look = screen->look && screen->own;
}

static shell_rc screens_layout(shell_screens *screens, const shell_wish *wish, shell_room *room) {
    layouthistory *history = &screens->rows[screens->open].history;
    layouthistory_wish inner = {.change = wish->change, .base = history->revision};
    uint32_t before = history->steps;
    bool undo = shell_is(wish->change, "undo");
    if (undo && screens->closed_at != 0) {
        shell_rc told = screens_reopen(screens);
        screens->closed_at = 0;
        return told;
    }
    if (!panels_can_take(wish->rows, wish->row_count, wish->change)) return SHELL_REFUSED;
    if (layouthistory_change(history, &inner, &room->changing) != LAYOUT_OK) return undo ? SHELL_NO_STEP : SHELL_REFUSED;
    if (core_str_starts_with(wish->change, shell_str("open "))) return SHELL_DONE;
    screens->closed_at = 0;
    screens_after(screens, wish->change, before);
    return SHELL_DONE;
}

shell_rc shell_change(shell_screens *screens, const shell_wish *wish, shell_room *room) {
    core_str_t line = {0};
    core_str_t place = {0};
    shell_said said = screens->said;
    shell_rc told;
    if (wish->base != screens->revision) return SHELL_OLD;
    if (screens->count == 0) return SHELL_REFUSED;
    screens->said = SHELL_SAID_NOTHING;
    if (!core_str_starts_with(wish->change, shell_str("screen "))) told = screens_layout(screens, wish, room);
    else {
        core_str_halve(wish->change, shell_str(" "), NULL, &line);
        core_str_halve(line, shell_str(" "), NULL, &place);
        told = core_str_starts_with(line, shell_str("open ")) ? screens_open(screens, place) : screens_arrange(screens, line, wish, room);
    }
    if (told == SHELL_DONE) screens->revision++;
    else screens->said = said;
    return told;
}
