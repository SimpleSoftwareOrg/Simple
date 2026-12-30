#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_LOOK_SRC_RUN_SCREEN_DATA_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_LOOK_SRC_RUN_SCREEN_DATA_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/run/disk_page/disk_page.h"
#include "systems/factory_work/run/run_look/run_look.h"

__attribute__((warn_unused_result)) const run_screen_patch *run_screen_shown_patch(const run_screen_sight *sight);
__attribute__((warn_unused_result)) bool run_screen_patch_publish(const run_screen_sight *sight);
__attribute__((warn_unused_result)) bool run_screen_patch_named(const run_screen_sight *sight);
__attribute__((warn_unused_result)) bool run_screen_patch_kept(const run_screen_sight *sight);
__attribute__((warn_unused_result)) bool run_screen_patch_noted(const run_screen_sight *sight);
__attribute__((warn_unused_result)) bool run_screen_patch_offers(const run_screen_sight *sight);
__attribute__((warn_unused_result)) bool run_screen_patch_writes(const run_screen_sight *sight);
void run_screen_say_guard(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_held(core_buf_t *into, const run_screen_sight *sight);
void run_screen_say_chain(core_buf_t *into, const run_screen_sight *sight);
__attribute__((warn_unused_result)) bool run_screen_shown_disk(const run_screen_sight *sight);
__attribute__((warn_unused_result)) disk_page_parts run_screen_disk_parts(const run_screen_sight *sight);
void run_screen_say_free(core_buf_t *into, const run_screen_sight *sight);
__attribute__((warn_unused_result)) uint8_t run_screen_free_tone(core_buf_t *room, const run_screen_sight *sight);
void run_screen_put_disk(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words);
__attribute__((warn_unused_result)) bool run_screen_can(const run_screen_sight *sight, uint8_t verb);
void run_screen_put_last(json_writer_t *writer, core_buf_t *words);
void run_screen_put_member(json_writer_t *writer, const char *key, core_str_t value);
void run_screen_put_patch(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words);
void run_screen_put_other(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words);
void run_screen_put_earlier(json_writer_t *writer, const run_screen_sight *sight, core_buf_t *words);

#endif
