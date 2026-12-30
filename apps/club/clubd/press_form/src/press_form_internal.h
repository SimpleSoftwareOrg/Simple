#ifndef APPS_CLUB_CLUBD_PRESS_FORM_SRC_PRESS_FORM_INTERNAL_H
#define APPS_CLUB_CLUBD_PRESS_FORM_SRC_PRESS_FORM_INTERNAL_H

#include "apps/club/clubd/press_form/press_form.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_deed.h"
#include "lib/view/may/may.h"
#include "lib/view/screenblock/screenblock.h"

enum { FORM_ARENA_BYTES = 1048576, FORM_WORDS_BYTES = 4096, FORM_SETS_BYTES = 256, FORM_LINE_BYTES = 1700 };
enum { FORM_MARK_BYTES = PRESS_FORM_ARGS_MAX + FORM_WORDS_BYTES + FORM_SETS_BYTES + 2 };

typedef struct press_form_room {
    core_arena_t arena;
    core_buf_t args;
    core_buf_t words;
    core_buf_t sets;
    pressfields fields;
    pressfields_faults faults;
    char args_bytes[PRESS_FORM_ARGS_MAX];
    char words_bytes[FORM_WORDS_BYTES];
    char sets_bytes[FORM_SETS_BYTES];
    char line_bytes[FORM_LINE_BYTES];
    char mark_bytes[FORM_MARK_BYTES];
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char arena_bytes[FORM_ARENA_BYTES];
} press_form_room;

typedef struct press_form_looking {
    const root_memory *memory;
    press_form_room *room;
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
__attribute__((warn_unused_result)) bool press_form_keep_look(const press_form_looking *looking);
__attribute__((warn_unused_result)) bool press_form_look_refuse(const press_form_looking *looking, const char *words);
void press_form_say(core_buf_t *out, const char *words);
__attribute__((warn_unused_result)) bool press_form_say_rights(core_buf_t *words, const may_areas *areas, const screenblock_need *need);
__attribute__((warn_unused_result)) bool press_form_card(const press_form_looking *looking, const front_press_name *name, const char *hex,
                                                           press_ask_ready *ready);
__attribute__((warn_unused_result)) bool press_form_faults(const pressfields_faults *faults, press_ask_ready *ready);
__attribute__((warn_unused_result)) bool press_form_refusal(core_str_t words, press_ask_ready *ready);
__attribute__((warn_unused_result)) bool press_form_merge(const press_form_looking *looking, press_form_command *command);

#endif
