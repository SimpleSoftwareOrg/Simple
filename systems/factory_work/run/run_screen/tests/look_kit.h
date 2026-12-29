#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_TESTS_LOOK_KIT_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_TESTS_LOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum { LOOK_KIT_RUN = 1000, LOOK_KIT_ISSUE = 576, LOOK_KIT_SECOND = 1000000, LOOK_KIT_FILL = 0x1A, LOOK_KIT_BYTES = 4096, LOOK_KIT_GIB = 1073741824 };

extern run_view look_kit_view;
extern run_ledger_book look_kit_ledger;
extern run_issues_book look_kit_issues;
extern disk_book look_kit_book;
extern disk_words_view look_kit_disk;
extern project_book look_kit_projects;
extern const run_screen_sight look_kit_sight;

__attribute__((warn_unused_result)) run_ledger_row *look_kit_open(uint8_t phase);
void look_kit_two_projects(uint32_t repository_bytes);
void look_kit_list(const char *text, uint32_t count);
void look_kit_rows(const char *rows);
__attribute__((warn_unused_result)) run_screen_patch *look_kit_patch(uint32_t part, uint32_t parts);
void look_kit_place(uint8_t root, uint64_t free_bytes, uint8_t level);
void look_kit_folder(uint32_t place, uint8_t label, int64_t read_us);
void look_kit_open_disks(void);
__attribute__((warn_unused_result)) bool look_kit_emits(void);
__attribute__((warn_unused_result)) bool look_kit_turns(void);
__attribute__((warn_unused_result)) bool look_kit_has(const char *part);
__attribute__((warn_unused_result)) bool look_kit_checks_known_values(bool paged);
__attribute__((warn_unused_result)) bool look_kit_values_lead(void);

#endif
