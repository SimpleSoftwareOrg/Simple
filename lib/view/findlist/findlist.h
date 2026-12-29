#ifndef LIB_VIEW_FINDLIST_FINDLIST_H
#define LIB_VIEW_FINDLIST_FINDLIST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    FINDLIST_ACTIONS_MAX = 200,
    FINDLIST_SCREENS_MAX = 64,
    FINDLIST_PANELS_MAX = 64,
    FINDLIST_FOUND_MAX = 40,
    FINDLIST_USED_MAX = 32,
    FINDLIST_LAST_ROWS = 6,
    FINDLIST_ROWS_MAX = 60,
    FINDLIST_TYPED_MAX = 128,
    FINDLIST_WORDS_MAX = 16,
    FINDLIST_TWIGS_MAX = FINDLIST_TYPED_MAX + 2
};

typedef enum { FINDLIST_DO = 0, FINDLIST_GO_TO, FINDLIST_PANELS, FINDLIST_FOUND, FINDLIST_LAST } findlist_group;

typedef enum { FINDLIST_NO = 0, FINDLIST_NOT_NOW, FINDLIST_YES } findlist_right;

typedef enum {
    FINDLIST_NOTHING = 0,
    FINDLIST_RUN,
    FINDLIST_OPEN_PAGE,
    FINDLIST_OPEN_SCREEN,
    FINDLIST_OPEN_PANEL,
    FINDLIST_OPEN_FOUND
} findlist_deed;

typedef struct findlist_action {
    core_str_t name;
    core_str_t title;
    core_str_t words;
    core_str_t keys;
    core_str_t arguments;
    core_str_t page;
    uint32_t right;
    bool can_be_undone;
    uint8_t reserved[3];
} findlist_action;

typedef struct findlist_place {
    core_str_t name;
    core_str_t title;
    core_str_t words;
    core_str_t note;
    bool open;
    uint8_t reserved[7];
} findlist_place;

typedef struct findlist_places {
    const findlist_place *rows;
    size_t count;
} findlist_places;

typedef struct findlist_answer {
    core_str_t reason;
    findlist_right right;
    uint8_t reserved[4];
} findlist_answer;

typedef findlist_answer (*findlist_may)(const void *person, const findlist_action *action);

typedef struct findlist_lists {
    const findlist_action *actions;
    size_t action_count;
    findlist_places screens;
    findlist_places panels;
    findlist_places found;
    const core_str_t *used;
    size_t used_count;
    findlist_may may;
    const void *person;
} findlist_lists;

typedef struct findlist_row {
    core_str_t name;
    core_str_t title;
    core_str_t note;
    core_str_t keys;
    findlist_group group;
    findlist_group source;
    uint32_t number;
    bool grey;
    uint8_t reserved[3];
} findlist_row;

typedef struct findlist_rows {
    findlist_row rows[FINDLIST_ROWS_MAX];
    uint32_t count;
    uint32_t left_out;
} findlist_rows;

typedef struct findlist_twig {
    uint32_t letter;
    uint32_t below;
    uint32_t beside;
    uint32_t word;
} findlist_twig;

typedef struct findlist_asked {
    findlist_twig twigs[FINDLIST_TWIGS_MAX];
    core_str_t typed;
    uint32_t count;
    uint32_t words;
    uint64_t read;
} findlist_asked;

typedef struct findlist_room {
    findlist_asked asked;
    findlist_answer answers[FINDLIST_ACTIONS_MAX];
    uint8_t scores[FINDLIST_LAST][FINDLIST_ACTIONS_MAX];
} findlist_room;

typedef struct findlist_choice {
    core_str_t name;
    core_str_t arguments;
    core_str_t reason;
    findlist_deed deed;
    uint8_t reserved[4];
} findlist_choice;

__attribute__((warn_unused_result)) bool findlist_find(const findlist_lists *lists, core_str_t typed, findlist_room *room, findlist_rows *rows);
void findlist_key(const findlist_row *row, core_buf_t *key);
__attribute__((warn_unused_result)) findlist_choice findlist_choose(const findlist_lists *lists, core_str_t key);

#endif
