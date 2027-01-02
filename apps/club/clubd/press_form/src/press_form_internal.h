#ifndef APPS_CLUB_CLUBD_PRESS_FORM_SRC_PRESS_FORM_INTERNAL_H
#define APPS_CLUB_CLUBD_PRESS_FORM_SRC_PRESS_FORM_INTERNAL_H

#include "apps/club/clubd/press_form/press_form_desk.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_deed.h"
#include "lib/view/may/may.h"
#include "lib/view/screenblock/screenblock.h"

typedef struct press_form_looking {
    const root_page_ports *ports;
    press_form_room *room;
    clubd_screens_room *screens;
    const json_value_t *args;
    int64_t now_utc;
    uint64_t now_ms;
    uint32_t person;
    uint8_t reserved[4];
} press_form_looking;

__attribute__((warn_unused_result)) const face_deed *press_form_deed(const front_press_name *name);
__attribute__((warn_unused_result)) const char *press_form_right(const press_form_looking *looking, const front_press_name *name);
__attribute__((warn_unused_result)) bool press_form_look(const press_form_looking *looking, const front_press_name *name);
__attribute__((warn_unused_result)) bool press_form_income_look(const press_form_looking *looking);
__attribute__((warn_unused_result)) bool press_form_cost_look(const press_form_looking *looking);
__attribute__((warn_unused_result)) bool press_form_answer_gap_look(const press_form_looking *looking);
__attribute__((warn_unused_result)) bool press_form_fill_costs_look(const press_form_looking *looking);
__attribute__((warn_unused_result)) bool press_form_till_day_look(const press_form_looking *looking);
__attribute__((warn_unused_result)) bool press_form_free_look(const press_form_looking *looking);
__attribute__((warn_unused_result)) bool press_form_keep_look(const press_form_looking *looking);
__attribute__((warn_unused_result)) bool press_form_drop_look(const press_form_looking *looking);
__attribute__((warn_unused_result)) bool press_form_look_refuse(const press_form_looking *looking, const char *words);
void press_form_say(core_buf_t *out, const char *words);
__attribute__((warn_unused_result)) bool press_form_say_rights(core_buf_t *words, const may_areas *areas, const screenblock_need *need);
__attribute__((warn_unused_result)) bool press_form_card(const press_form_looking *looking, const front_press_name *name, const char *hex,
                                                           press_ask_ready *ready);
__attribute__((warn_unused_result)) bool press_form_faults(const press_form_room *room, press_ask_ready *ready);
__attribute__((warn_unused_result)) bool press_form_refusal(core_str_t words, press_ask_ready *ready);
__attribute__((warn_unused_result)) bool press_form_merge(const press_form_looking *looking, press_form_command *command);
__attribute__((warn_unused_result)) const char *press_form_keep(press_form_desk *desk, const press_form_looking *looking,
                                                                const front_press_name *name, const screenasks_number *number);

#endif
