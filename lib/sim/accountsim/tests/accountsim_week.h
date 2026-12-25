#ifndef LIB_SIM_ACCOUNTSIM_TESTS_ACCOUNTSIM_WEEK_H
#define LIB_SIM_ACCOUNTSIM_TESTS_ACCOUNTSIM_WEEK_H

#include <stdint.h>

#include "lib/sim/accountsim/accountsim.h"

enum { ACCOUNTSIM_WEEK_ACCOUNTS = 4, ACCOUNTSIM_WEEK_SESSIONS = 32 };

static const uint64_t ACCOUNTSIM_WEEK_END_MS = 604800000;

typedef struct accountsim_week {
    accountsim sim;
    accountsim_account accounts[ACCOUNTSIM_ACCOUNTS];
    accountsim_turn turns[ACCOUNTSIM_TURNS];
    accountsim_script script;
    uint32_t account_count;
    uint64_t digest;
    uint64_t words[ACCOUNTSIM_DONE + 1];
} accountsim_week;

void accountsim_week_lay(accountsim_week *week, uint64_t seed, uint32_t accounts, uint32_t sessions);
void accountsim_week_run(accountsim_week *week, uint64_t step_ms);

#endif
