#ifndef APPS_CLUB_CLUBD_PRESS_FORM_PRESS_FORM_DESK_H
#define APPS_CLUB_CLUBD_PRESS_FORM_PRESS_FORM_DESK_H

#include <stdint.h>

#include "apps/club/clubd/press_ask/press_ask_desk.h"
#include "apps/club/clubd/press_form/press_form.h"
#include "apps/club/screens/clubd_screens_room.h"

enum { FORM_ARENA_BYTES = 1048576, FORM_WORDS_BYTES = 4096, FORM_SETS_BYTES = 4096, FORM_LINE_BYTES = 1700,
       FORM_KEPT_BYTES = 98304 };
enum { FORM_MARK_BYTES = PRESS_FORM_ARGS_MAX + FORM_WORDS_BYTES + FORM_SETS_BYTES + 2 };

typedef struct press_form_room {
    core_arena_t arena;
    core_buf_t args;
    core_buf_t words;
    core_buf_t sets;
    pressfields fields;
    pressfields_faults faults;
    bool sets_replaces;
    char args_bytes[PRESS_FORM_ARGS_MAX];
    char words_bytes[FORM_WORDS_BYTES];
    char sets_bytes[FORM_SETS_BYTES];
    char line_bytes[FORM_LINE_BYTES];
    char mark_bytes[FORM_MARK_BYTES];
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char arena_bytes[FORM_ARENA_BYTES];
} press_form_room;

typedef struct press_form_kept {
    screenasks_number number;
    const front_press_name *name;
    uint32_t person;
    uint32_t args_offset;
    uint32_t args_bytes;
} press_form_kept;

typedef struct press_form_desk {
    const root_page_ports *ports;
    press_ask_desk *asks;
    clubd_screens_room *screens;
    screenasks_book book;
    screenasks_question question;
    press_form_kept kept[SCREENASKS_OPEN_MAX];
    uint32_t kept_used;
    char kept_args[FORM_KEPT_BYTES];
    press_form_room room;
} press_form_desk;

void press_form_told(press_form_desk *desk, const root_page_ports *ports, press_ask_desk *asks, clubd_screens_room *screens);
__attribute__((warn_unused_result)) press_form_step press_form_tap(press_form_desk *desk, const front_press_name *name, const pageserve_press *press,
                                                                  press_form_out *out);
__attribute__((warn_unused_result)) const front_press_name *press_form_holds(const press_form_desk *desk, const pageserve_press *press);
__attribute__((warn_unused_result)) press_form_step press_form_yes(press_form_desk *desk, const pageserve_press *press, press_form_out *out);
__attribute__((warn_unused_result)) screenasks_answer press_form_no(press_form_desk *desk, const pageserve_press *press);

#endif
