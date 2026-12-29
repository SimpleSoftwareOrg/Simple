#ifndef LIB_VIEW_ANSWERBAR_ANSWERBAR_H
#define LIB_VIEW_ANSWERBAR_ANSWERBAR_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/a2ui/a2ui.h"
#include "lib/view/layout/layout.h"
#include "lib/view/screenasks/screenasks.h"

enum {
    ANSWERBAR_ANSWERS_MAX = 5,
    ANSWERBAR_WORDS_MAX = 80,
    ANSWERBAR_FOLLOWS_MAX = 160,
    ANSWERBAR_COUNT_MAX = 999,
    ANSWERBAR_REST_MS = 500,
    ANSWERBAR_TOUCH_MS = 120000,
    ANSWERBAR_COMPONENTS = 21,
    ANSWERBAR_PROPS = 43,
    ANSWERBAR_DATA = 8,
    ANSWERBAR_TEXT = 10240,
    ANSWERBAR_JSON_BYTES = 1024,
    ANSWERBAR_LINE_BYTES = 256
};

enum {
    ANSWERBAR_ABOUT_MONEY = 1,
    ANSWERBAR_ABOUT_RIGHTS = 2,
    ANSWERBAR_ABOUT_DELETION = 4,
    ANSWERBAR_ABOUT_ALL = 7
};

typedef enum { ANSWERBAR_YES = 0, ANSWERBAR_BACK, ANSWERBAR_ASK } answerbar_kind;

typedef struct answerbar_answer {
    core_str_t words;
    core_str_t follows;
    uint32_t action;
    answerbar_kind kind;
    bool lasts;
    bool touch;
} answerbar_answer;

typedef struct answerbar_decision {
    uint64_t work;
    uint8_t shown[SCREENASKS_HASH_BYTES];
    answerbar_answer answers[ANSWERBAR_ANSWERS_MAX];
    uint32_t count;
    uint32_t remarks;
    uint32_t unchecked;
    uint32_t about;
    core_str_t silence;
} answerbar_decision;

typedef struct answerbar_moment {
    uint64_t person;
    uint64_t now;
    screenasks_number fresh;
    uint8_t newest[SCREENASKS_HASH_BYTES];
} answerbar_moment;

typedef struct answerbar_press {
    screenasks_number number;
    uint32_t slot;
    uint32_t remarks;
    bool gives;
} answerbar_press;

typedef struct answerbar_touch {
    screenasks_number number;
    uint64_t touched;
    bool good;
} answerbar_touch;

typedef struct answerbar_given {
    screenasks_number number;
    uint8_t shown[SCREENASKS_HASH_BYTES];
    uint64_t person;
    uint64_t work;
    uint64_t touched;
    uint32_t action;
    uint32_t slot;
    uint32_t remarks;
    answerbar_kind kind;
} answerbar_given;

typedef enum {
    ANSWERBAR_EMPTY = 0,
    ANSWERBAR_ASKING,
    ANSWERBAR_TOUCHING,
    ANSWERBAR_STORING,
    ANSWERBAR_DONE,
    ANSWERBAR_STALE
} answerbar_phase;

typedef enum {
    ANSWERBAR_NO_NOTICE = 0,
    ANSWERBAR_WORK_CHANGED,
    ANSWERBAR_TOO_QUICK,
    ANSWERBAR_TOO_LATE,
    ANSWERBAR_NOT_TOUCHED,
    ANSWERBAR_NOT_STORED,
    ANSWERBAR_REMARKS_CHANGED
} answerbar_notice;

typedef struct answerbar_bar {
    screenasks_book *book;
    uint64_t person;
    uint64_t work;
    uint64_t since;
    uint64_t pressed;
    screenasks_number number;
    uint8_t shown[SCREENASKS_HASH_BYTES];
    uint8_t offer[SCREENASKS_HASH_BYTES];
    uint32_t actions[ANSWERBAR_ANSWERS_MAX];
    answerbar_kind kinds[ANSWERBAR_ANSWERS_MAX];
    bool touches[ANSWERBAR_ANSWERS_MAX];
    uint32_t count;
    uint32_t chosen;
    uint32_t remarks;
    uint32_t written;
    answerbar_phase phase;
    answerbar_notice notice;
    answerbar_given given;
} answerbar_bar;

typedef enum {
    ANSWERBAR_NOTHING = 0,
    ANSWERBAR_REFUSED,
    ANSWERBAR_AGAIN,
    ANSWERBAR_CHOSEN,
    ANSWERBAR_CHANGED,
    ANSWERBAR_TOUCH,
    ANSWERBAR_GIVEN
} answerbar_told;

typedef struct answerbar_sheet {
    a2ui_view_surface_t *out;
    a2ui_view_scratch_t *scratch;
    char json[ANSWERBAR_JSON_BYTES];
    char line[ANSWERBAR_LINE_BYTES];
} answerbar_sheet;

void answerbar_init(answerbar_bar *bar, screenasks_book *book);
__attribute__((warn_unused_result)) bool answerbar_show(answerbar_bar *bar, const answerbar_decision *decision, const answerbar_moment *moment);
void answerbar_close(answerbar_bar *bar, const answerbar_moment *moment);

__attribute__((warn_unused_result)) bool answerbar_read(const a2ui_in_event_t *event, core_str_t line, answerbar_press *press);
__attribute__((warn_unused_result)) answerbar_told answerbar_take(answerbar_bar *bar, const answerbar_press *press, const answerbar_moment *moment,
                                                                  answerbar_given *given);
__attribute__((warn_unused_result)) answerbar_told answerbar_touched(answerbar_bar *bar, const answerbar_touch *touch, const answerbar_moment *moment,
                                                                     answerbar_given *given);
__attribute__((warn_unused_result)) answerbar_told answerbar_stored(answerbar_bar *bar, const screenasks_number *number, bool stored,
                                                                    const answerbar_moment *moment);

__attribute__((warn_unused_result)) a2ui_view_rc_t answerbar_draw(const answerbar_bar *bar, const answerbar_decision *decision, answerbar_sheet *sheet);
__attribute__((warn_unused_result)) bool answerbar_waits(const answerbar_decision *decision);
__attribute__((warn_unused_result)) bool answerbar_layout_fits(const layout *tree);

#endif
