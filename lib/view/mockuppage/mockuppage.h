#ifndef LIB_VIEW_MOCKUPPAGE_MOCKUPPAGE_H
#define LIB_VIEW_MOCKUPPAGE_MOCKUPPAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/a2ui/a2ui.h"
#include "lib/view/answerbar/answerbar.h"
#include "lib/view/marks/marks.h"
#include "lib/view/mockup/mockup.h"

enum {
    MOCKUPPAGE_REMARKS_MAX = 40,
    MOCKUPPAGE_TEXT_MAX = MARKS_TEXT_MAX,
    MOCKUPPAGE_SHOWN_MAX = 200,
    MOCKUPPAGE_ASKED_MAX = 400,
    MOCKUPPAGE_PAIR_PARTS = 380,
    MOCKUPPAGE_PAIR_BYTES = 55296,
    MOCKUPPAGE_OWN_PARTS = 35,
    MOCKUPPAGE_JSON_BYTES = 32768,
    MOCKUPPAGE_LINE_BYTES = 1024,
    MOCKUPPAGE_PRESS_BYTES = 16384,
    MOCKUPPAGE_HASH_BYTES = 32
};

typedef enum { MOCKUPPAGE_NEW = 0, MOCKUPPAGE_OPEN, MOCKUPPAGE_CHANGED } mockuppage_fate;

typedef enum { MOCKUPPAGE_QUIET = 0, MOCKUPPAGE_NO_JUMP, MOCKUPPAGE_NO_ROOM, MOCKUPPAGE_NO_WORDS } mockuppage_note;

typedef enum {
    MOCKUPPAGE_NOTHING = 0,
    MOCKUPPAGE_REFUSED,
    MOCKUPPAGE_LOOKED,
    MOCKUPPAGE_MOVED,
    MOCKUPPAGE_STAYED,
    MOCKUPPAGE_PLACED,
    MOCKUPPAGE_KEPT,
    MOCKUPPAGE_LEFT,
    MOCKUPPAGE_DROPPED
} mockuppage_told;

typedef enum {
    MOCKUPPAGE_NO_PRESS = 0,
    MOCKUPPAGE_PRESS_LOOK,
    MOCKUPPAGE_PRESS_TAP,
    MOCKUPPAGE_PRESS_PLACE,
    MOCKUPPAGE_PRESS_KEEP,
    MOCKUPPAGE_PRESS_LEAVE,
    MOCKUPPAGE_PRESS_DROP
} mockuppage_pressed;

typedef struct mockuppage_row {
    core_str_t text;
    core_str_t part;
    core_str_t screen;
    marks_place place;
    uint32_t number;
    uint32_t variant;
    uint32_t width;
    mockuppage_fate fate;
} mockuppage_row;

typedef struct mockuppage_opening {
    const mockup_set *set;
    const mockuppage_row *rows;
    const mockup_files *files;
    const uint8_t *digest;
    uint32_t row_count;
    uint32_t agreed;
    uint32_t window;
    bool phone;
    uint8_t reserved[3];
} mockuppage_opening;

typedef struct mockuppage_spot {
    char part[MOCKUP_NAME_MAX + 4];
    marks_place place;
    uint32_t variant;
    uint32_t screen;
    uint32_t width;
} mockuppage_spot;

typedef struct mockuppage_remark {
    char text[MOCKUPPAGE_TEXT_MAX + 4];
    mockuppage_spot spot;
    uint32_t number;
    mockuppage_fate fate;
} mockuppage_remark;

typedef struct mockuppage_state {
    mockuppage_remark rows[MOCKUPPAGE_REMARKS_MAX];
    mockuppage_spot field;
    uint32_t count;
    uint32_t next;
    uint32_t variant;
    uint32_t second;
    uint32_t screen;
    uint32_t width;
    uint32_t window;
    uint32_t agreed;
    mockuppage_note note;
    bool marking;
    bool writing;
    bool phone;
    uint8_t reserved[1];
} mockuppage_state;

typedef struct mockuppage_eyes {
    const mockup_set *set;
    mockup_room *room;
    mockup_parts *found;
} mockuppage_eyes;

typedef struct mockuppage_press {
    core_str_t view;
    core_str_t source;
    core_str_t screen;
    core_str_t text;
    marks_place place;
    uint32_t number;
    mockuppage_pressed kind;
} mockuppage_press;

typedef struct mockuppage_press_room {
    _Alignas(8) unsigned char bytes[MOCKUPPAGE_PRESS_BYTES];
} mockuppage_press_room;

typedef struct mockuppage_sheet {
    char json[MOCKUPPAGE_JSON_BYTES];
    char words[MOCKUPPAGE_LINE_BYTES];
    char clean[MOCKUPPAGE_LINE_BYTES];
} mockuppage_sheet;

typedef struct mockuppage_page {
    mockuppage_eyes eyes;
    const mockuppage_state *state;
    const answerbar_bar *bar;
    const answerbar_decision *decision;
    answerbar_sheet *answers;
    mockuppage_sheet *sheet;
    core_str_t asked;
} mockuppage_page;

__attribute__((warn_unused_result)) bool mockuppage_digest(const mockup_files *files, uint8_t digest[MOCKUPPAGE_HASH_BYTES]);
__attribute__((warn_unused_result)) bool mockuppage_begin(mockuppage_state *state, const mockuppage_opening *opening);
__attribute__((warn_unused_result)) mockuppage_told mockuppage_take(mockuppage_state *state, const mockuppage_eyes *eyes, const mockuppage_press *press);
__attribute__((warn_unused_result)) uint32_t mockuppage_new_remarks(const mockuppage_state *state);
__attribute__((warn_unused_result)) bool mockuppage_fits(const mockup_set *set, uint32_t first, uint32_t second);

__attribute__((warn_unused_result)) mockuppage_pressed mockuppage_read(const a2ui_in_event_t *event, core_str_t line, mockuppage_press_room *room,
                                                                       mockuppage_press *press);
__attribute__((warn_unused_result)) a2ui_view_rc_t mockuppage_draw(const mockuppage_page *page, a2ui_view_surface_t *out, a2ui_view_scratch_t *scratch);
__attribute__((warn_unused_result)) bool mockuppage_marked(const mockuppage_eyes *eyes, const mockuppage_remark *remark, marks_parts *parts,
                                                           marks_press *press);

#endif
