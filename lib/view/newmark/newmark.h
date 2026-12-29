#ifndef LIB_VIEW_NEWMARK_NEWMARK_H
#define LIB_VIEW_NEWMARK_NEWMARK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/a2ui/a2ui.h"
#include "lib/view/answerbar/answerbar.h"

enum {
    NEWMARK_CHANGES_MAX = 4,
    NEWMARK_PLACES_MAX = 4,
    NEWMARK_SAYS_MAX = 80,
    NEWMARK_PLACE_MAX = 64,
    NEWMARK_ADDRESS_MAX = 96,
    NEWMARK_REMARK_MAX = 2000,
    NEWMARK_TYPED_MAX = 8192,
    NEWMARK_JSON_MAX = 12288,
    NEWMARK_LINE_MAX = 256,
    NEWMARK_FOLLOWS_ROOM = 168,
    NEWMARK_SIGN_COMPONENTS = 2,
    NEWMARK_COMPONENTS = 22,
    NEWMARK_PROPS = 34,
    NEWMARK_DATA = 4,
    NEWMARK_TEXT = 16640
};

typedef enum { NEWMARK_WAITS = 0, NEWMARK_FURTHER, NEWMARK_TAKEN_BACK, NEWMARK_STOPPED } newmark_state;

typedef enum { NEWMARK_MORE = 1, NEWMARK_BACK } newmark_answered;

typedef struct newmark_change {
    uint64_t question;
    uint64_t release;
    uint64_t person;
    core_str_t says;
    core_str_t places[NEWMARK_PLACES_MAX];
    core_str_t elsewhere;
    uint8_t shown[SCREENASKS_HASH_BYTES];
    uint32_t place_count;
    uint32_t reach;
    uint32_t reach_of;
    newmark_state state;
    bool touch;
    uint8_t reserved[7];
} newmark_change;

typedef struct newmark_marks {
    uint64_t person;
    const newmark_change *changes;
    const core_str_t *drawn;
    uint32_t change_count;
    uint32_t drawn_count;
    bool busy;
    uint8_t reserved[7];
} newmark_marks;

typedef struct newmark_view {
    uint64_t open;
    uint64_t late;
    uint32_t remark_bytes;
    bool too_long;
    uint8_t reserved[3];
    char remark[NEWMARK_REMARK_MAX];
} newmark_view;

typedef enum { NEWMARK_NO_PRESS = 0, NEWMARK_OPEN, NEWMARK_CLOSE, NEWMARK_KEEP } newmark_wish;

typedef struct newmark_press {
    newmark_wish wish;
    uint32_t typed_bytes;
    uint64_t question;
    char typed[NEWMARK_TYPED_MAX];
} newmark_press;

typedef enum {
    NEWMARK_NOTHING = 0,
    NEWMARK_OPENED,
    NEWMARK_CLOSED,
    NEWMARK_KEPT,
    NEWMARK_TOO_LONG,
    NEWMARK_BUSY,
    NEWMARK_ALREADY,
    NEWMARK_CHANGED,
    NEWMARK_GIVEN
} newmark_told;

typedef struct newmark_asked {
    answerbar_decision decision;
    char follows[NEWMARK_FOLLOWS_ROOM];
} newmark_asked;

typedef struct newmark_record {
    uint64_t question;
    uint64_t release;
    uint64_t person;
    uint64_t touched;
    core_str_t remark;
    uint8_t shown[SCREENASKS_HASH_BYTES];
    newmark_answered answer;
    uint8_t reserved[4];
} newmark_record;

typedef struct newmark_sheet {
    a2ui_view_surface_t *out;
    a2ui_view_scratch_t *scratch;
    char json[NEWMARK_JSON_MAX];
    char line[NEWMARK_LINE_MAX];
} newmark_sheet;

__attribute__((warn_unused_result)) bool newmark_sound(const newmark_change *change);
__attribute__((warn_unused_result)) bool newmark_any(const newmark_marks *marks);
__attribute__((warn_unused_result)) bool newmark_has(const newmark_marks *marks, core_str_t place);

__attribute__((warn_unused_result)) a2ui_view_rc_t newmark_sign(const newmark_marks *marks, core_str_t place, const char *part, newmark_sheet *sheet);
__attribute__((warn_unused_result)) a2ui_view_rc_t newmark_line(const newmark_marks *marks, const newmark_view *view, newmark_sheet *sheet);

__attribute__((warn_unused_result)) bool newmark_read(const a2ui_in_event_t *event, core_str_t line, newmark_press *press);
__attribute__((warn_unused_result)) newmark_told newmark_take(newmark_view *view, const newmark_marks *marks, const newmark_press *press);
__attribute__((warn_unused_result)) bool newmark_decision(const newmark_marks *marks, const newmark_view *view, newmark_asked *asked);
__attribute__((warn_unused_result)) newmark_told newmark_answer(newmark_view *view, const newmark_marks *marks, const answerbar_given *given,
                                                                newmark_record *record);

#endif
