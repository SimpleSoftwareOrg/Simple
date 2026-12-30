#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_TESTS_ROOM_KIT_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_TESTS_ROOM_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum { ROOM_KIT_FRAME_BYTES = 8192, ROOM_KIT_TYPED_MOST = 1024, ROOM_KIT_LOG_MOST = 6144, ROOM_KIT_PARTS = 1000 };

enum { ROOM_KIT_ALL = 0, ROOM_KIT_NOTE = 1 };

__attribute__((warn_unused_result)) bool room_kit_draw(void);
__attribute__((warn_unused_result)) bool room_kit_said(core_str_t key);
__attribute__((warn_unused_result)) size_t room_kit_words(uint8_t page);
__attribute__((warn_unused_result)) const a2ui_view_surface_t *room_kit_surface(void);
__attribute__((warn_unused_result)) run_ledger_said room_kit_said_at_most(uint32_t state);
void room_kit_title(run_ledger_row *row, const char *letter);
void room_kit_pull(run_ledger_row *row);
__attribute__((warn_unused_result)) run_ledger_row *room_kit_fullest(uint8_t phase, uint8_t stage, uint8_t reason);
__attribute__((warn_unused_result)) run_ledger_row *room_kit_fullest_patch(void);

#endif
