#ifndef APPS_FACTORY_FIRST_TESTS_FIRST_KIT_H
#define APPS_FACTORY_FIRST_TESTS_FIRST_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/first/first.h"
#include "lib/mod/project/catalog/project_book.h"

enum { FIRST_KIT_NOW_S = 1000000, FIRST_KIT_SECOND = 1000000, FIRST_KIT_MESSAGE = 4096, FIRST_KIT_ISSUES = 100 };

typedef struct first_kit_run {
    const char *title;
    uint64_t run_id;
    uint32_t project;
    uint32_t ago_s;
    uint8_t phase;
    uint8_t reserved[7];
} first_kit_run;

extern run_view first_kit_view;
extern run_ledger_book first_kit_ledger;
extern run_issues_book first_kit_issues;
extern project_book first_kit_projects;
extern first_facts first_kit_facts;
extern run_screen_sight first_kit_sight;
extern first_memory first_kit_memory;
extern uint32_t first_kit_reads;
extern uint32_t first_kit_comps;

void first_kit_open(void);
__attribute__((warn_unused_result)) run_ledger_row *first_kit_add(const first_kit_run *run);
void first_kit_pull(run_ledger_row *row, uint8_t pull_state);
void first_kit_says(run_ledger_row *row, const char *message);
void first_kit_fill(void);
__attribute__((warn_unused_result)) bool first_kit_draws(void);
__attribute__((warn_unused_result)) bool first_kit_draws_runs(void);
__attribute__((warn_unused_result)) bool first_kit_turns(void);
__attribute__((warn_unused_result)) const char *first_kit_text(void);
__attribute__((warn_unused_result)) bool first_kit_has(const char *part);

#endif
