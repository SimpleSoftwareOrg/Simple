#ifndef LIB_SIM_ACCOUNTSIM_TESTS_ACCOUNTSIM_KIT_H
#define LIB_SIM_ACCOUNTSIM_TESTS_ACCOUNTSIM_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/accountsim/accountsim.h"

enum { ACCOUNTSIM_KIT_NEWS = 64, ACCOUNTSIM_KIT_FIVE_HOURS_MS = 18000000, ACCOUNTSIM_KIT_WEEK_MS = 604800000 };

typedef struct accountsim_kit accountsim_kit;
typedef void (*accountsim_kit_answer)(accountsim_kit *kit, const accountsim_news *news);

typedef struct accountsim_kit_ops {
    accountsim_kit_answer answer;
} accountsim_kit_ops;

struct accountsim_kit {
    accountsim sim;
    accountsim_account accounts[ACCOUNTSIM_ACCOUNTS];
    accountsim_turn turns[ACCOUNTSIM_TURNS];
    accountsim_script script;
    accountsim_news news[ACCOUNTSIM_KIT_NEWS];
    uint32_t told;
    const accountsim_kit_ops *ops;
};

__attribute__((warn_unused_result)) accountsim_window accountsim_kit_window(uint64_t limit, accountsim_begin begin);
void accountsim_kit_lay(accountsim_kit *kit, uint32_t turns);
__attribute__((warn_unused_result)) bool accountsim_kit_open(accountsim_kit *kit, uint32_t accounts, uint64_t now_ms);
__attribute__((warn_unused_result)) accountsim_rc accountsim_kit_start(accountsim_kit *kit, uint32_t session, uint32_t account);
__attribute__((warn_unused_result)) accountsim_rc accountsim_kit_go_on(accountsim_kit *kit, accountsim_place place);

#endif
