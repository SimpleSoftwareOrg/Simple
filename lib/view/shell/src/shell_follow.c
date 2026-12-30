#include <string.h>

#include "lib/view/shell/src/shell_internal.h"

static bool follow_row_sound(const shell_standards *standards, uint32_t index, shell_room *room) {
    const shell_standard *row = &standards->rows[index];
    if (!shell_is_key(row->key) || !shell_is_name(row->name)) return false;
    for (uint32_t other = 0; other < index; other++) {
        if (core_str_eq(standards->rows[other].key, row->key) || core_str_eq(standards->rows[other].name, row->name)) return false;
    }
    return layouthistory_begin(&room->fresh, row->layout, &room->changing) == LAYOUT_OK;
}

static bool follow_sound(const shell_standards *standards, shell_room *room) {
    if (standards->count == 0 || standards->count > SHELL_SCREENS_MAX) return false;
    for (uint32_t index = 0; index < standards->count; index++) {
        if (!follow_row_sound(standards, index, room)) return false;
    }
    return true;
}

static uint32_t follow_find(const shell_standards *standards, core_str_t key) {
    uint32_t index = 0;
    while (index < standards->count && !core_str_eq(standards->rows[index].key, key)) index++;
    return index;
}

static void follow_put(char *room, size_t size, core_str_t text) {
    memset(room, 0, size);
    memcpy(room, text.ptr, text.len);
}

static bool follow_place(shell_screen *screen, const shell_standard *row, shell_room *room) {
    memset(screen, 0, sizeof *screen);
    if (layouthistory_begin(&screen->history, row->layout, &room->changing) != LAYOUT_OK) return false;
    follow_put(screen->name, sizeof screen->name, row->name);
    follow_put(screen->key, sizeof screen->key, row->key);
    return true;
}

static bool follow_is_same(const shell_screens *screens, const shell_standards *standards, shell_room *room) {
    if (screens->count != standards->count) return false;
    for (uint32_t index = 0; index < standards->count; index++) {
        const shell_standard *row = &standards->rows[index];
        const shell_screen *screen = &screens->rows[index];
        if (layouthistory_begin(&room->fresh, row->layout, &room->changing) != LAYOUT_OK) return false;
        if (!shell_is(row->key, screen->key) || !shell_is(row->name, screen->name)) return false;
        if (memcmp(room->fresh.standard, screen->history.standard, sizeof room->fresh.standard) != 0) return false;
    }
    return true;
}

static bool follow_all(shell_screens *screens, const shell_standards *standards, shell_room *room) {
    char key[SHELL_KEY_MAX + 4];
    uint32_t place;
    if (follow_is_same(screens, standards, room)) return false;
    memcpy(key, screens->rows[screens->open].key, sizeof key);
    for (uint32_t index = 0; index < SHELL_SCREENS_MAX; index++) {
        if (index < standards->count && follow_place(&screens->rows[index], &standards->rows[index], room)) continue;
        memset(&screens->rows[index], 0, sizeof screens->rows[index]);
    }
    place = follow_find(standards, shell_str(key));
    screens->count = standards->count;
    screens->open = place < standards->count ? place : 0;
    return true;
}

static void follow_anew(shell_screen *screen, const layouthistory *fresh) {
    memcpy(&screen->history, fresh, sizeof screen->history);
    memset(screen->lines, 0, sizeof screen->lines);
    screen->began_own = false;
}

static void note_changed(bool *changed) {
    if (changed != NULL) *changed = true;
}

static void follow_changed(shell_screen *screen, const layouthistory *fresh) {
    if (!screen->own) {
        follow_anew(screen, fresh);
        return;
    }
    memcpy(screen->history.standard, fresh->standard, sizeof screen->history.standard);
    screen->own = !core_str_eq(layouthistory_text(&screen->history), shell_str(screen->history.standard));
    screen->began_own = true;
    screen->look = screen->own;
}

static void follow_one(shell_screen *screen, const shell_standards *standards, shell_room *room, bool *changed) {
    uint32_t row = follow_find(standards, shell_str(screen->key));
    if (screen->key[0] == '\0') return;
    if (row == standards->count) {
        memset(screen->key, 0, sizeof screen->key);
        note_changed(changed);
        return;
    }
    if (layouthistory_begin(&room->fresh, standards->rows[row].layout, &room->changing) != LAYOUT_OK) return;
    if (memcmp(room->fresh.standard, screen->history.standard, sizeof room->fresh.standard) == 0) return;
    follow_changed(screen, &room->fresh);
    note_changed(changed);
}

static bool follow_is_known(const shell_screens *screens, core_str_t key) {
    for (uint32_t index = 0; index < screens->known_count; index++) {
        if (shell_is(key, screens->known[index])) return true;
    }
    return false;
}

static bool follow_name_free(const shell_screens *screens, core_str_t name) {
    for (uint32_t index = 0; index < screens->count; index++) {
        if (shell_is(name, screens->rows[index].name)) return false;
    }
    return screens->closed_at == 0 || !shell_is(name, screens->closed.name);
}

static bool follow_new(shell_screens *screens, const shell_standards *standards, shell_room *room) {
    uint32_t most = screens->closed_at == 0 ? SHELL_SCREENS_MAX : SHELL_SCREENS_MAX - 1;
    bool changed = false;
    for (uint32_t index = 0; index < standards->count; index++) {
        const shell_standard *row = &standards->rows[index];
        if (follow_is_known(screens, row->key) || screens->count >= most || !follow_name_free(screens, row->name)) continue;
        if (!follow_place(&screens->rows[screens->count], row, room)) continue;
        screens->count++;
        changed = true;
    }
    return changed;
}

static bool follow_own(shell_screens *screens, const shell_standards *standards, shell_room *room) {
    bool changed = false;
    for (uint32_t index = 0; index < screens->count; index++) follow_one(&screens->rows[index], standards, room, &changed);
    if (screens->closed_at != 0) follow_one(&screens->closed, standards, room, NULL);
    return follow_new(screens, standards, room) || changed;
}

static bool follow_touched(const shell_screens *screens) {
    bool touched = screens->arranged;
    for (uint32_t index = 0; index < screens->count; index++) touched = touched || screens->rows[index].own;
    return touched;
}

bool shell_follow(shell_screens *screens, const shell_standards *standards, shell_room *room) {
    bool changed;
    if (!follow_sound(standards, room)) return false;
    changed = follow_touched(screens) ? follow_own(screens, standards, room) : follow_all(screens, standards, room);
    if (changed) screens->revision++;
    memset(screens->known, 0, sizeof screens->known);
    screens->known_count = standards->count;
    for (uint32_t index = 0; index < standards->count; index++) follow_put(screens->known[index], sizeof screens->known[index], standards->rows[index].key);
    return true;
}

bool shell_begin(shell_screens *screens, const shell_standards *standards, shell_room *room) {
    memset(screens, 0, sizeof *screens);
    return shell_follow(screens, standards, room);
}
