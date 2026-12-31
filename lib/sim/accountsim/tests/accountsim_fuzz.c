#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/sim/accountsim/tests/accountsim_kit.h"

enum { ACCOUNTS = 2, WINDOWS = 2, SESSIONS = 3, TURNS = 4, END_MS = 4000, PAUSE_MS = 50, STEP_MS = 500, TIME_MS = 256, LENGTH_MS = 2048 };

typedef struct fuzz_turn {
    uint32_t tokens[ACCOUNTSIM_KINDS];
    uint32_t again;
    uint16_t think_ms;
    uint16_t command_ms;
    uint16_t fault;
    uint16_t in_a_box;
} fuzz_turn;

typedef struct fuzz_window {
    uint64_t limit;
    uint32_t weight_milli[ACCOUNTSIM_KINDS];
    uint16_t length_ms;
    uint16_t phase_ms;
    uint16_t limit_shift;
    uint16_t begin;
} fuzz_window;

typedef struct fuzz_account {
    uint16_t window_count;
    uint16_t hides_reset;
    fuzz_window windows[WINDOWS];
} fuzz_account;

typedef struct fuzz_input {
    uint64_t seed;
    uint32_t step_ms;
    uint16_t model;
    uint16_t silent_ms;
    fuzz_account accounts[ACCOUNTS];
    fuzz_turn turns[TURNS];
    uint32_t chances[ACCOUNTSIM_FAULTS];
} fuzz_input;

static const boxsim_script g_box = {.step_count = 0};
static fuzz_input g_input;
static accountsim_kit g_kit;
static uint64_t g_digest;
static uint64_t g_last_ms;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void put(uint64_t value) {
    g_digest = (g_digest ^ value) * 1099511628211u;
}

static uint64_t full_until(const accountsim_kit *kit, uint32_t account) {
    const accountsim_account *owner = &kit->accounts[account];
    uint32_t model = kit->script.model;
    uint64_t latest_ms = 0;
    for (uint32_t index = 0; index < owner->window_count; index++) {
        const accountsim_level level = accountsim_look(&kit->sim, account, index);
        uint64_t limit = owner->windows[index].limit[model];
        if (limit != 0 && level.used_milli[model] >= limit * 1000 && level.until_ms > latest_ms) latest_ms = level.until_ms;
    }
    return latest_ms;
}

static void check(const accountsim_kit *kit, const accountsim_news *news) {
    uint64_t latest_ms = full_until(kit, news->account);
    require(news->at_ms >= g_last_ms && news->at_ms == kit->sim.now_ms && news->back_ms > news->at_ms);
    require((news->box == &g_box) == (news->word == ACCOUNTSIM_WANTS_A_BOX));
    if (news->word != ACCOUNTSIM_LIMIT || latest_ms == 0) return;
    require(news->back_ms == (kit->accounts[news->account].hides_reset ? ACCOUNTSIM_NEVER : latest_ms));
}

static void answer(accountsim_kit *kit, const accountsim_news *news) {
    const accountsim_place place = {
        .at_ms = news->at_ms + PAUSE_MS, .account = 1 - news->account, .machine = news->word, .turn = news->turn};
    check(kit, news);
    g_last_ms = news->at_ms;
    put(news->at_ms);
    put(news->back_ms);
    put((uint64_t)news->session << 8 | news->word);
    put((uint64_t)news->account << 8 | news->turn);
    put(news->machine);
    if (news->word < ACCOUNTSIM_FAULTS) require(accountsim_go_on(&kit->sim, news->session, &place) == ACCOUNTSIM_OK);
    if (news->word == ACCOUNTSIM_WANTS_A_BOX) require(accountsim_box_ended(&kit->sim, news->session, place.at_ms));
}

static accountsim_window window_of(const fuzz_window *given) {
    accountsim_window window = {.length_ms = given->length_ms % LENGTH_MS + 1u};
    uint64_t limit = given->limit >> given->limit_shift % 64;
    window.phase_ms = given->phase_ms % window.length_ms;
    window.begin = given->begin % 2 == 0 ? ACCOUNTSIM_FIXED : ACCOUNTSIM_FIRST_USE;
    for (uint32_t model = 0; model < ACCOUNTSIM_MODELS; model++) window.limit[model] = (limit >> model) % (ACCOUNTSIM_LIMIT_MOST + 1);
    for (uint32_t kind = 0; kind < ACCOUNTSIM_KINDS; kind++) {
        window.weight_milli[kind] = given->weight_milli[kind] % (ACCOUNTSIM_WEIGHT_MOST + 1);
    }
    return window;
}

static void lay_accounts(void) {
    for (uint32_t account = 0; account < ACCOUNTS; account++) {
        const fuzz_account *given = &g_input.accounts[account];
        accountsim_account *made = &g_kit.accounts[account];
        made->window_count = given->window_count % (WINDOWS + 1);
        made->hides_reset = given->hides_reset % 2 != 0;
        for (uint32_t index = 0; index < WINDOWS; index++) made->windows[index] = window_of(&given->windows[index]);
    }
}

static void lay_script(void) {
    for (uint32_t turn = 0; turn < TURNS; turn++) {
        const fuzz_turn *given = &g_input.turns[turn];
        accountsim_turn *made = &g_kit.turns[turn];
        *made = (accountsim_turn){.again = given->again, .think_ms = given->think_ms % TIME_MS};
        if (given->in_a_box % 2 != 0) made->box = &g_box;
        else made->command_ms = given->command_ms % TIME_MS;
        made->fault = given->fault % ACCOUNTSIM_FAULTS;
        memcpy(made->tokens, given->tokens, sizeof made->tokens);
    }
    for (uint32_t word = ACCOUNTSIM_LIMIT; word < ACCOUNTSIM_FAULTS; word++) {
        g_kit.script.chances[word] = g_input.chances[word] % (ACCOUNTSIM_CERTAIN / ACCOUNTSIM_FAULTS);
    }
    g_kit.script.limit_ms = g_input.chances[0] % TIME_MS;
    g_kit.script.model = g_input.model % ACCOUNTSIM_MODELS;
    g_kit.script.silent_ms = g_input.silent_ms % TIME_MS;
}

static const accountsim_kit_ops fuzz_kit_ops = {.answer = answer};

static uint64_t digest_with(uint64_t step_ms) {
    g_digest = 0;
    g_last_ms = 0;
    accountsim_kit_lay(&g_kit, TURNS);
    lay_accounts();
    lay_script();
    g_kit.ops = &fuzz_kit_ops;
    require(accountsim_kit_open(&g_kit, ACCOUNTS, 0));
    simrng_seed(&g_kit.sim.random, g_input.seed);
    for (uint32_t session = 0; session < SESSIONS; session++) {
        require(accountsim_kit_start(&g_kit, session, session % ACCOUNTS) == ACCOUNTSIM_OK);
    }
    for (uint64_t now_ms = 0; now_ms < END_MS;) {
        now_ms = now_ms + step_ms < END_MS ? now_ms + step_ms : END_MS;
        accountsim_advance(&g_kit.sim, now_ms);
        require(g_kit.sim.now_ms == now_ms && accountsim_next_ms(&g_kit.sim) > now_ms);
    }
    return g_digest;
}

static void fill(const uint8_t *data, size_t size) {
    uint8_t bytes[sizeof g_input] = {0};
    for (size_t index = 0; size != 0 && index < sizeof bytes; index++) bytes[index] = data[index % size];
    memcpy(&g_input, bytes, sizeof bytes);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fill(data, size);
    require(digest_with(END_MS) == digest_with(STEP_MS - g_input.step_ms % STEP_MS));
    return 0;
}
