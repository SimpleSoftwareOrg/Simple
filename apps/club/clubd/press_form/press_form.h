#ifndef APPS_CLUB_CLUBD_PRESS_FORM_PRESS_FORM_H
#define APPS_CLUB_CLUBD_PRESS_FORM_PRESS_FORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/press_ask/press_ask.h"
#include "lib/base/core/buf.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/mod/press/press.h"
#include "lib/view/pressfields/pressfields.h"
#include "systems/front/system/front_press.h"

enum { PRESS_FORM_ARGS_MAX = 1536 };

typedef struct press_form_command {
    uint8_t shown[PRESS_SHOWN_BYTES];
    uint32_t args_bytes;
    uint16_t family;
    uint16_t action;
    char args[PRESS_FORM_ARGS_MAX];
} press_form_command;

typedef enum { PRESS_FORM_SAID = 0, PRESS_FORM_ANSWERED = 1, PRESS_FORM_SENDS = 2, PRESS_FORM_EARLY = 3 } press_form_step;

typedef struct press_form_out {
    press_ask_ready *ready;
    press_form_command *command;
    const char *words;
} press_form_out;

__attribute__((warn_unused_result)) const front_press_name *press_form_named(core_str_t tap);
__attribute__((warn_unused_result)) bool press_form_describe(const front_press_name *name, pressfields *fields, core_arena_t *arena);
__attribute__((warn_unused_result)) bool press_form_tell(const front_press_name *name, core_buf_t *out);

#endif
