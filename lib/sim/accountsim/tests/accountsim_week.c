#include "lib/sim/accountsim/tests/accountsim_week.h"
#include "lib/sim/testfit/testfit.h"

#include <string.h>

enum { HOUR_MS = 3600000, FIVE_HOURS = 5, WEEK_HOURS = 168, TWICE_AN_HOUR = 1800000, SOON_MS = 30000 };

static void put(accountsim_week *week, uint64_t value) {
    week->digest = (week->digest ^ value) * 1099511628211u;
}

static accountsim_place place_after(const accountsim_week *week, const accountsim_news *news) {
    accountsim_place place = {.at_ms = news->at_ms + SOON_MS, .account = news->account, .machine = news->machine, .turn = news->turn};
    if (news->word == ACCOUNTSIM_LIMIT) {
        place.at_ms = news->at_ms + TWICE_AN_HOUR;
        place.account = (news->account + 1) % week->account_count;
    }
    if (news->word == ACCOUNTSIM_NO_RESULT) {
        place.machine = 1 - news->machine;
        place.turn = news->turn / 2;
    }
    return place;
}

static void told(void *context, const accountsim_news *news) {
    accountsim_week *week = context;
    accountsim_place place = place_after(week, news);
    put(week, news->at_ms);
    put(week, news->session);
    put(week, news->turn);
    put(week, news->account);
    put(week, news->word);
    week->words[news->word]++;
    if (news->word != ACCOUNTSIM_DONE) {
        testfit_sure(accountsim_go_on(&week->sim, news->session, &place) == ACCOUNTSIM_OK);
        return;
    }
    place = (accountsim_place){.at_ms = news->at_ms + 1000, .account = news->account};
    testfit_sure(accountsim_start(&week->sim, news->session, &week->script, &place) == ACCOUNTSIM_OK);
}

static void lay_accounts(accountsim_week *week) {
    for (uint32_t account = 0; account < ACCOUNTSIM_ACCOUNTS; account++) {
        accountsim_window window = {.length_ms = (uint64_t)FIVE_HOURS * HOUR_MS, .limit = {300000}, .weight_milli = {1000, 100, 5000}};
        window.begin = ACCOUNTSIM_FIRST_USE;
        week->accounts[account].windows[0] = window;
        window.begin = ACCOUNTSIM_FIXED;
        window.length_ms = (uint64_t)WEEK_HOURS * HOUR_MS;
        window.phase_ms = (uint64_t)account * HOUR_MS;
        window.limit[0] = 6000000;
        week->accounts[account].windows[1] = window;
        week->accounts[account].window_count = 2;
    }
}

static void lay_script(accountsim_week *week) {
    for (uint32_t turn = 0; turn < ACCOUNTSIM_TURNS; turn++) {
        week->turns[turn] = (accountsim_turn){.tokens = {100 + turn * 37 % 500, 1000 * (turn % 7), 10 * (turn % 11)},
                                              .again = 2000,
                                              .think_ms = 60000 + turn * 7919 % 120000,
                                              .command_ms = 30000 + turn * 104729 % 600000};
    }
    week->script = (accountsim_script){.turns = week->turns, .turn_count = ACCOUNTSIM_TURNS, .silent_ms = 300000, .limit_ms = HOUR_MS};
    for (uint32_t word = ACCOUNTSIM_LIMIT; word < ACCOUNTSIM_FAULTS; word++) week->script.chances[word] = 10000;
}

static const accountsim_hooks_ops week_hooks_ops = {.told = told};

void accountsim_week_lay(accountsim_week *week, uint64_t seed, uint32_t accounts, uint32_t sessions) {
    const accountsim_setup setup = {.accounts = week->accounts, .account_count = accounts, .seed = seed, .hooks = {week, &week_hooks_ops}};
    memset(week, 0, sizeof *week);
    week->digest = 14695981039346656037u;
    week->account_count = accounts;
    lay_accounts(week);
    lay_script(week);
    testfit_sure(accountsim_init(&week->sim, &setup));
    for (uint32_t session = 0; session < sessions; session++) {
        const accountsim_place place = {.at_ms = (uint64_t)session * 1000, .account = session % accounts};
        testfit_sure(accountsim_start(&week->sim, session, &week->script, &place) == ACCOUNTSIM_OK);
    }
}

void accountsim_week_run(accountsim_week *week, uint64_t step_ms) {
    for (uint64_t now_ms = 0; now_ms < ACCOUNTSIM_WEEK_END_MS;) {
        now_ms = now_ms + step_ms < ACCOUNTSIM_WEEK_END_MS ? now_ms + step_ms : ACCOUNTSIM_WEEK_END_MS;
        accountsim_advance(&week->sim, now_ms);
    }
}
