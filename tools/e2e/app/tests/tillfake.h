#ifndef TOOLS_E2E_APP_TESTS_TILLFAKE_H
#define TOOLS_E2E_APP_TESTS_TILLFAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "tools/e2e/app/e2e_app.h"

enum { TILLFAKE_RECEIPTS = 2300, TILLFAKE_PASS_PAGES = 20 };

typedef enum { TILLFAKE_NO_CRASH = 0, TILLFAKE_AT_THE_CUT, TILLFAKE_AT_THE_NEXT_PULL } tillfake_crash;

parity_new_rc tillfake_run(tillfake_crash crash, uint32_t steps);
uint32_t tillfake_crashes(void);
bool tillfake_cut_between_equal_times(void);
uint32_t tillfake_longest_repeat(void);
uint32_t tillfake_stored_once(void);
uint32_t tillfake_stored(void);
bool tillfake_said(const char *text);
bool tillfake_ended_with(const char *text);

#endif
