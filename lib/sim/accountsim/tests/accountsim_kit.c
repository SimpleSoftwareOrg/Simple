#include "lib/sim/accountsim/tests/accountsim_kit.h"

#include <stddef.h>
#include <string.h>

static void told(void *context, const accountsim_news *news) {
    accountsim_kit *kit = context;
    if (kit->told < ACCOUNTSIM_KIT_NEWS) kit->news[kit->told] = *news;
    kit->told++;
    if (kit->ops != NULL && kit->ops->answer != NULL) kit->ops->answer(kit, news);
}

accountsim_window accountsim_kit_window(uint64_t limit, accountsim_begin begin) {
    return (accountsim_window){.length_ms = ACCOUNTSIM_KIT_FIVE_HOURS_MS, .limit = {limit}, .weight_milli = {1000, 100, 5000}, .begin = begin};
}

void accountsim_kit_lay(accountsim_kit *kit, uint32_t turns) {
    memset(kit, 0, sizeof *kit);
    for (uint32_t account = 0; account < ACCOUNTSIM_ACCOUNTS; account++) {
        kit->accounts[account].window_count = 1;
        kit->accounts[account].windows[0] = accountsim_kit_window(1000, ACCOUNTSIM_FIRST_USE);
    }
    for (uint32_t turn = 0; turn < ACCOUNTSIM_TURNS; turn++) {
        kit->turns[turn] = (accountsim_turn){.tokens = {100, 1000, 20}, .think_ms = 60000, .command_ms = 30000};
    }
    kit->script = (accountsim_script){.turns = kit->turns, .turn_count = turns};
}

static const accountsim_hooks_ops kit_hooks_ops = {.told = told};

bool accountsim_kit_open(accountsim_kit *kit, uint32_t accounts, uint64_t now_ms) {
    const accountsim_setup setup = {
        .accounts = kit->accounts, .account_count = accounts, .seed = 1, .now_ms = now_ms, .hooks = {kit, &kit_hooks_ops}};
    kit->told = 0;
    return accountsim_init(&kit->sim, &setup);
}

accountsim_rc accountsim_kit_start(accountsim_kit *kit, uint32_t session, uint32_t account) {
    const accountsim_place place = {.account = account};
    return accountsim_start(&kit->sim, session, &kit->script, &place);
}

accountsim_rc accountsim_kit_go_on(accountsim_kit *kit, accountsim_place place) {
    return accountsim_go_on(&kit->sim, 0, &place);
}
