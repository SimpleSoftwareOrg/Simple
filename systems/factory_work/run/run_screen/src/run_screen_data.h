#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_SRC_RUN_SCREEN_DATA_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_SRC_RUN_SCREEN_DATA_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

a2ui_view_rc_t run_screen_data(const uiscreens_draw *draw, const run_screen_sight *sight);
bool run_screen_can(const run_screen_sight *sight, uint8_t verb);
void run_screen_put_last(json_writer_t *writer, core_buf_t *words);
void run_screen_put_member(json_writer_t *writer, const char *key, core_str_t value);
void run_screen_put_patch(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words);
void run_screen_put_other(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words);
void run_screen_put_earlier(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words);

#endif
