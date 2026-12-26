#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/pickrule/pickrule.h"
#include "lib/sim/simrng/simrng.h"

enum {
    ACCOUNTS = 6,
    LOANS = 4,
    BINDINGS = 2,
    VENDORS = 3,
    RUNGS = 20,
    BYTES = 512,
    FEW = 3,
    WORDS = 4,
    CHANGES = 5,
    PACES = 7,
    HOURS = 8,
    NOW = 4,
    OFTEN = 8
};

static uint8_t g_bytes[BYTES];
static uint32_t g_cursor;
static pickrule_account g_accounts[ACCOUNTS];
static pickrule_loan g_loans[LOANS];
static pickrule_binding g_bindings[BINDINGS];
static pickrule_vendor g_vendors[VENDORS];
static pickrule_rung g_rungs[RUNGS];
static pickrule_question g_question;
static pickrule_answer g_answer;
static pickrule_answer g_again;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t below(uint32_t most) {
    return g_bytes[g_cursor++ % BYTES] % most;
}

static uint32_t often(uint32_t usual, uint32_t most) {
    uint32_t other = below(most);
    return below(OFTEN) == 0 ? other : usual;
}

static void fill_bytes(const uint8_t *data, size_t size) {
    simrng_t random;
    uint64_t seed = size;
    for (size_t index = 0; index < size; index++) seed = seed * 31 + data[index];
    simrng_seed(&random, seed);
    for (size_t index = 0; index < BYTES; index++) g_bytes[index] = (uint8_t)simrng_below(&random, UINT8_MAX + 1u);
    if (size != 0) memcpy(g_bytes, data, size < BYTES ? size : BYTES);
    g_cursor = 0;
}

static void fill_accounts(void) {
    uint32_t turn = below(ACCOUNTS);
    for (uint32_t index = 0; index < ACCOUNTS; index++) {
        g_accounts[index] = (pickrule_account){
            .number = (index + turn) % ACCOUNTS + 1,
            .owner = below(FEW),
            .reset_us = below(HOURS),
            .forecast_ppm = below(HOURS),
            .goal_ppm = below(HOURS),
            .vendor = below(2),
            .login = (pickrule_login)often(PICKRULE_LOGIN_PLAN, WORDS),
            .pace = (pickrule_pace)below(PACES),
        };
        g_accounts[index].reset_known = below(WORDS) != 0;
        g_accounts[index].forecast_known = below(WORDS) != 0;
        g_accounts[index].for_own_work = below(2) != 0;
        g_accounts[index].of_factory_owner = below(2) != 0;
    }
}

static void fill_people(void) {
    for (uint32_t index = 0; index < LOANS; index++) {
        g_loans[index] = (pickrule_loan){.account = below(ACCOUNTS + 1), .person = below(FEW)};
        g_loans[index].goal = below(FEW);
        g_loans[index].until_us = below(HOURS);
    }
    for (uint32_t index = 0; index < BINDINGS; index++) {
        g_bindings[index] = (pickrule_binding){.goal = below(FEW), .vendor = below(2)};
        g_bindings[index].account = below(ACCOUNTS + 1);
    }
    g_question = (pickrule_question){.person = often(1, FEW), .job = 1, .rung = 1};
    g_question.goal = often(1, FEW);
    g_question.work = (pickrule_work)below(FEW);
    g_question.code = (pickrule_code)below(WORDS);
    g_question.logins = often(PICKRULE_LOGIN_PLAN | PICKRULE_LOGIN_KEY, WORDS);
    g_question.own_work = below(WORDS) == 0;
}

static void fill_rules(void) {
    for (uint32_t index = 0; index < VENDORS; index++) {
        g_vendors[index] = (pickrule_vendor){.number = index};
        g_vendors[index].own_program = often(index + 1, WORDS);
        g_vendors[index].login_of_others = (pickrule_word)often(PICKRULE_YES, WORDS);
        g_vendors[index].public_code = (pickrule_word)often(PICKRULE_YES, WORDS);
        g_vendors[index].change = (pickrule_change)below(CHANGES);
    }
    for (uint32_t index = 0; index < RUNGS; index++) {
        g_rungs[index] = (pickrule_rung){.model = index, .vendor = below(2)};
        g_rungs[index].job = often(1, 2);
        g_rungs[index].rung = often(1, FEW);
        g_rungs[index].work = (pickrule_work)below(FEW);
        g_rungs[index].program = often(g_rungs[index].vendor + 1, WORDS);
        g_rungs[index].keeps = (pickrule_word)often(PICKRULE_NO, WORDS);
    }
}

static bool is_lent(const pickrule_account *account) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < LOANS; index++) {
        const pickrule_loan *loan = &g_loans[index];
        bool person = loan->person == g_question.person || loan->person == 0;
        bool goal = loan->goal == g_question.goal || loan->goal == 0;
        found += loan->account == account->number && person && goal && loan->until_us > NOW ? 1u : 0u;
    }
    return found != 0;
}

static bool is_own(const pickrule_account *account) {
    return g_question.own_work ? account->for_own_work : account->owner == g_question.person;
}

static bool is_usable(const pickrule_account *account) {
    return is_own(account) || (!g_question.own_work && is_lent(account));
}

static bool login_fits(const pickrule_account *account, const pickrule_rung *rung) {
    const pickrule_vendor *vendor = &g_vendors[rung->vendor];
    bool plan = account->login == PICKRULE_LOGIN_PLAN && g_question.logins % 2 == 1 && rung->program != 0 && rung->program == vendor->own_program;
    bool key = account->login == PICKRULE_LOGIN_KEY && g_question.logins >= 2;
    return (plan || key) && (account->of_factory_owner || vendor->login_of_others == PICKRULE_YES);
}

static bool code_fits(const pickrule_rung *rung) {
    bool public_fits = g_vendors[rung->vendor].public_code == PICKRULE_YES;
    bool private_fits = rung->keeps == PICKRULE_NO;
    if (g_question.code == PICKRULE_CODE_PUBLIC) return public_fits;
    return private_fits && (public_fits || g_question.code == PICKRULE_CODE_PRIVATE);
}

static bool rules_fit(const pickrule_account *account, const pickrule_rung *rung) {
    return account->vendor == rung->vendor && is_usable(account) && login_fits(account, rung) && code_fits(rung);
}

static const pickrule_account *account_at(uint64_t number) {
    for (uint32_t index = 0; index < ACCOUNTS; index++) {
        if (g_accounts[index].number == number) return &g_accounts[index];
    }
    return NULL;
}

static uint64_t bound_or_oldest(uint32_t vendor) {
    uint64_t own = 0;
    uint64_t lent = 0;
    for (uint32_t index = 0; index < BINDINGS; index++) {
        if (g_bindings[index].goal == g_question.goal && g_bindings[index].vendor == vendor) return g_bindings[index].account;
    }
    for (uint64_t number = ACCOUNTS; number != 0; number--) {
        const pickrule_account *account = account_at(number);
        if (account->vendor != vendor || !is_usable(account)) continue;
        if (is_own(account)) own = number;
        lent = number;
    }
    return own != 0 ? own : lent;
}

static uint64_t neighbour(const pickrule_rung *rung) {
    uint64_t own = 0;
    uint64_t lent = 0;
    for (uint64_t number = ACCOUNTS; number != 0; number--) {
        const pickrule_account *account = account_at(number);
        if (!rules_fit(account, rung) || account->pace != PICKRULE_PACE_NOW) continue;
        if (is_own(account)) own = number;
        lent = number;
    }
    return own != 0 ? own : lent;
}

static uint64_t expected_in(const pickrule_rung *rung) {
    const pickrule_account *first = account_at(bound_or_oldest(rung->vendor));
    if (first == NULL || !rules_fit(first, rung)) return 0;
    if (first->pace == PICKRULE_PACE_NOW) return first->number;
    return g_vendors[rung->vendor].change == PICKRULE_CHANGE_BY_ITSELF ? neighbour(rung) : 0;
}

static bool is_wished(const pickrule_rung *rung) {
    bool plain = g_question.work == PICKRULE_PLAIN;
    bool work = plain ? rung->work == PICKRULE_PLAIN : rung->work == PICKRULE_HARD;
    return work && rung->job == 1 && rung->rung == 1;
}

static void check_choice(void) {
    bool asked = g_question.person != 0 && g_question.goal != 0;
    uint64_t account = 0;
    uint32_t row = 0;
    for (uint32_t index = 0; index < RUNGS && account == 0 && asked; index++) {
        row = index;
        if (is_wished(&g_rungs[index])) account = expected_in(&g_rungs[index]);
    }
    require(g_answer.account == account);
    require(account == 0 || (g_answer.rung_row == row && g_answer.model == row && g_answer.program == g_rungs[row].program));
    require(account == 0 || is_usable(account_at(account)));
}

static bool names_time(const pickrule_refusal *refusal) {
    const pickrule_account *account = account_at(refusal->account);
    bool pace = refusal->reason >= PICKRULE_LIMITED && refusal->reason <= PICKRULE_NO_ROOM;
    return pace && account->reset_known && account->reset_us > NOW;
}

static void check_refusals(void) {
    int64_t earliest = INT64_MAX;
    require(g_answer.refused_count <= PICKRULE_REFUSED_MOST);
    require(g_answer.refused_more == 0 || g_answer.refused_count == PICKRULE_REFUSED_MOST);
    for (uint32_t index = 0; index < g_answer.refused_count; index++) {
        const pickrule_refusal *refusal = &g_answer.refused[index];
        require(refusal->reason >= PICKRULE_NO_ACCOUNT && refusal->reason <= PICKRULE_NOT_MEASURED);
        require(is_wished(&g_rungs[refusal->rung_row]));
        if (names_time(refusal) && account_at(refusal->account)->reset_us < earliest) earliest = account_at(refusal->account)->reset_us;
    }
    if (g_answer.account != 0 || g_answer.refused_more != 0) return;
    require(g_answer.again_known == (earliest != INT64_MAX));
    require(!g_answer.again_known || (g_answer.again_us == earliest && g_answer.reason == PICKRULE_WAITS));
}

static void check_proposal(const pickrule_rows *rows) {
    for (uint32_t vendor = 0; vendor < VENDORS; vendor++) {
        pickrule_proposal proposal = pickrule_propose(rows, g_question.person, vendor);
        const pickrule_account *account = account_at(proposal.account);
        require((account != NULL) == (proposal.reason == PICKRULE_PROPOSES_MOST_ROOM));
        require(account == NULL || (account->owner == g_question.person && account->vendor == vendor));
        require(account == NULL || g_vendors[vendor].change != PICKRULE_CHANGE_NEVER);
    }
    pickrule_choose(rows, &g_question, NOW, &g_again);
    require(g_again.account == g_answer.account && g_again.reason == g_answer.reason);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    pickrule_rows rows = {
        .accounts = g_accounts,
        .loans = g_loans,
        .bindings = g_bindings,
        .vendors = g_vendors,
        .rungs = g_rungs,
        .account_count = ACCOUNTS,
        .loan_count = LOANS,
        .binding_count = BINDINGS,
        .vendor_count = VENDORS,
        .rung_count = RUNGS,
    };
    fill_bytes(data, size);
    fill_accounts();
    fill_people();
    fill_rules();
    pickrule_choose(&rows, &g_question, NOW, &g_answer);
    check_choice();
    check_refusals();
    check_proposal(&rows);
    return 0;
}
