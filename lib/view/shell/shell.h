#ifndef LIB_VIEW_SHELL_SHELL_H
#define LIB_VIEW_SHELL_SHELL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/a2ui/a2ui.h"
#include "lib/view/layouthistory/layouthistory.h"
#include "lib/view/panels/panels.h"

enum {
    SHELL_SCREENS_MAX = 8,
    SHELL_ENTRIES_MAX = 8,
    SHELL_FOOT_MAX = 2,
    SHELL_LOW_ENTRIES = 4,
    SHELL_FIGURES_MAX = 6,
    SHELL_SOURCES_MAX = 32,
    SHELL_NAME_MAX = 32,
    SHELL_KEY_MAX = LAYOUT_NAME_MAX,
    SHELL_LABEL_MAX = 32,
    SHELL_WORDS_MAX = 160,
    SHELL_COUNT_MAX = 999,
    SHELL_COMPONENTS_MAX = 60,
    SHELL_PARTS_MAX = 100,
    SHELL_JSON_BYTES = 8192,
    SHELL_LINE_BYTES = 512,
    SHELL_PRESS_BYTES = 8192
};

typedef enum { SHELL_ALL = 0, SHELL_FOOT } shell_place;

typedef enum { SHELL_NO_NEWS = 0, SHELL_WELL, SHELL_BROKEN, SHELL_STUCK } shell_state;

typedef enum { SHELL_SAID_NOTHING = 0, SHELL_SAID_UNDONE, SHELL_SAID_STANDARD, SHELL_SAID_CLOSED, SHELL_SAID_BACK } shell_said;

typedef enum {
    SHELL_DONE = 0,
    SHELL_OLD,
    SHELL_REFUSED,
    SHELL_NO_STEP,
    SHELL_FULL,
    SHELL_LAST,
    SHELL_BAD_NAME,
    SHELL_TAKEN
} shell_rc;

typedef enum {
    SHELL_NO_PRESS = 0,
    SHELL_PRESS_CHANGE,
    SHELL_PRESS_ENTRY,
    SHELL_PRESS_FIGURE,
    SHELL_PRESS_MAIN,
    SHELL_PRESS_FIND,
    SHELL_PRESS_STOP
} shell_pressed;

typedef struct shell_standard {
    core_str_t key;
    core_str_t name;
    core_str_t layout;
} shell_standard;

typedef struct shell_standards {
    const shell_standard *rows;
    uint32_t count;
    uint8_t reserved[4];
} shell_standards;

typedef struct shell_screen {
    layouthistory history;
    char name[SHELL_NAME_MAX + 4];
    char key[SHELL_KEY_MAX + 4];
    char lines[LAYOUTHISTORY_STEPS_MAX][LAYOUT_CHANGE_MAX + 4];
    bool own;
    bool began_own;
    bool look;
    uint8_t reserved[1];
} shell_screen;

typedef struct shell_screens {
    shell_screen rows[SHELL_SCREENS_MAX];
    shell_screen closed;
    char known[SHELL_SCREENS_MAX][SHELL_KEY_MAX + 4];
    char said_line[LAYOUT_CHANGE_MAX + 4];
    uint32_t known_count;
    uint32_t count;
    uint32_t open;
    uint32_t revision;
    uint32_t closed_at;
    shell_said said;
    bool arranged;
    uint8_t reserved[3];
} shell_screens;

typedef struct shell_room {
    layouthistory_room changing;
    layouthistory fresh;
} shell_room;

typedef struct shell_wish {
    core_str_t change;
    core_str_t name;
    const panels_row *rows;
    uint32_t row_count;
    uint32_t base;
} shell_wish;

typedef struct shell_entry {
    const char *name;
    const char *icon;
    core_str_t label;
    uint32_t count;
    uint32_t broken;
    uint32_t warned;
    shell_place place;
} shell_entry;

typedef struct shell_figure {
    const char *name;
    core_str_t words;
} shell_figure;

typedef struct shell_source {
    core_str_t name;
    shell_state state;
    uint8_t reserved[4];
} shell_source;

typedef struct shell_sheet {
    char json[SHELL_JSON_BYTES];
    char words[SHELL_LINE_BYTES];
    char clean[SHELL_LINE_BYTES];
} shell_sheet;

typedef struct shell_page {
    const panels_page *panels;
    const shell_screens *screens;
    const shell_entry *entries;
    const shell_figure *figures;
    const shell_source *sources;
    shell_sheet *sheet;
    core_str_t alarm;
    core_str_t since;
    core_str_t stop;
    core_str_t main;
    core_str_t news;
    uint32_t entry_count;
    uint32_t figure_count;
    uint32_t source_count;
    bool phone;
    uint8_t reserved[3];
} shell_page;

typedef struct shell_press {
    shell_pressed kind;
    uint32_t base;
    core_str_t change;
    core_str_t name;
} shell_press;

typedef struct shell_press_room {
    _Alignas(8) unsigned char bytes[SHELL_PRESS_BYTES];
} shell_press_room;

__attribute__((warn_unused_result)) bool shell_begin(shell_screens *screens, const shell_standards *standards, shell_room *room);
__attribute__((warn_unused_result)) bool shell_follow(shell_screens *screens, const shell_standards *standards, shell_room *room);
__attribute__((warn_unused_result)) shell_rc shell_change(shell_screens *screens, const shell_wish *wish, shell_room *room);

__attribute__((warn_unused_result)) a2ui_view_rc_t shell_draw(const shell_page *page, a2ui_view_surface_t *out, a2ui_view_scratch_t *scratch);
void shell_sentence(const shell_page *page, core_buf_t *words);
__attribute__((warn_unused_result)) shell_pressed shell_read(const a2ui_in_event_t *event, core_str_t line, shell_press_room *room, shell_press *press);

#endif
