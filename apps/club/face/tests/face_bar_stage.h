#ifndef APPS_CLUB_FACE_TESTS_FACE_BAR_STAGE_H
#define APPS_CLUB_FACE_TESTS_FACE_BAR_STAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/tests/face_day_stage.h"
#include "apps/club/face/tests/invented/invented_menu.h"
#include "apps/club/face/tests/invented/invented_recipes.h"
#include "systems/money/pos/catalog/pos_catalog.h"

enum { BAR_STAGE_CHANGE = 9, BAR_STAGE_ASKED_CENTS = 12345, BAR_STAGE_NEW = 30, BAR_STAGE_UNIT = 1000 };

__attribute__((warn_unused_result)) bool face_bar_stage_begin(face_day_stage *stage, invented_words words);
__attribute__((warn_unused_result)) bool face_bar_stage_ask(uint32_t pos_id, uint8_t mask, uint8_t forbid);
__attribute__((warn_unused_result)) bool face_bar_stage_applied(uint32_t key, uint32_t change, uint32_t pos_id);
__attribute__((warn_unused_result)) bool face_bar_stage_refused(const char *reason);
__attribute__((warn_unused_result)) bool face_bar_stage_gone(uint32_t pos_id);
__attribute__((warn_unused_result)) bool face_bar_stage_item(uint32_t key, uint32_t pos_id, const char *name);
__attribute__((warn_unused_result)) bool face_bar_stage_new(uint32_t key, const char *name);
__attribute__((warn_unused_result)) bool face_bar_stage_new_for(uint32_t key, const char *name, int32_t cents);
__attribute__((warn_unused_result)) bool face_bar_stage_new_refused(uint32_t key);
__attribute__((warn_unused_result)) bool face_bar_stage_group_ask(uint32_t group, uint8_t mask, const char *name);
__attribute__((warn_unused_result)) bool face_bar_stage_group_refused(void);
__attribute__((warn_unused_result)) bool face_bar_stage_recipe(uint32_t pos_id, int32_t units);

#endif
