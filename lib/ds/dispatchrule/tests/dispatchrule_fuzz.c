#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/dispatchrule/dispatchrule.h"

enum { FEW = 3, NEEDS = 4, ANSWERS = 7, EDGE = 34 };

typedef struct fuzz_input {
    uint64_t item;
    uint32_t what;
    uint32_t state;
    uint32_t job;
    uint32_t touches;
    uint32_t bits;
    uint32_t count;
    uint32_t rows[DISPATCHRULE_RULES_MOST];
} fuzz_input;

static fuzz_input g_input;
static dispatchrule_table g_table;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void bring_values_near(void) {
    if (g_input.bits / 2 % 2 == 0) return;
    g_input.what %= FEW;
    g_input.state %= FEW;
    g_input.job %= CREWROLE_JOBS + 2;
    g_input.touches %= FEW;
    g_input.count %= EDGE;
}

static void fill_table(void) {
    g_table.count = g_input.count;
    for (uint32_t index = 0; index < DISPATCHRULE_RULES_MOST; index++) {
        uint32_t seed = g_input.rows[index];
        g_table.rows[index] = (dispatchrule_rule){.what = (dispatchrule_what)(seed % FEW),
                                                  .state = (dispatchrule_state)(seed / 4 % FEW),
                                                  .item = (dispatchrule_needs)(seed / 16 % NEEDS),
                                                  .open = (dispatchrule_needs)(seed / 64 % NEEDS),
                                                  .answer = (dispatchrule_answer)(seed / 256 % ANSWERS),
                                                  .jobs = seed / 4096};
    }
}

static bool has(uint32_t set, uint32_t bit) {
    for (uint32_t step = 0; step < bit; step++) set /= 2;
    return set % 2 == 1;
}

static bool fits(const dispatchrule_rule *rule, const dispatchrule_event *event) {
    if (g_input.what == 0 || g_input.state == 0 || g_input.job > CREWROLE_JOBS) return false;
    if (rule->what != event->what || rule->state != event->state || !has(rule->jobs, g_input.job)) return false;
    return has(rule->item, g_input.item == 0 ? 0 : 1) && has(rule->open, event->open ? 1 : 0);
}

static uint32_t only_fitting(const dispatchrule_event *event) {
    uint32_t fitting = 0;
    uint32_t sum = 0;
    for (uint32_t index = 0; index < g_table.count && index < DISPATCHRULE_RULES_MOST; index++) {
        bool fit = fits(&g_table.rows[index], event);
        require(dispatchrule_fits(&g_table.rows[index], event) == fit);
        fitting += fit ? 1u : 0u;
        sum += fit ? index + 1u : 0u;
    }
    return fitting == 1 ? sum : 0;
}

static void check(const dispatchrule_event *event) {
    dispatchrule_decision decision = dispatchrule_decide(&g_table, event);
    uint32_t rule = only_fitting(event);
    uint32_t answer = rule == 0 ? 0 : g_table.rows[rule - 1u].answer;
    bool stands = answer > 0 && answer < DISPATCHRULE_LEAD && g_input.touches == 1 && g_table.count <= DISPATCHRULE_RULES_MOST;
    require(decision.rule == (stands ? rule : 0u));
    require(decision.answer == (stands ? answer : DISPATCHRULE_LEAD));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    if (size > 0) memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    bring_values_near();
    fill_table();
    check(&(dispatchrule_event){.item = g_input.item,
                                .what = (dispatchrule_what)g_input.what,
                                .state = (dispatchrule_state)g_input.state,
                                .job = (crewrole_job)g_input.job,
                                .touches = (dispatchrule_touches)g_input.touches,
                                .open = g_input.bits % 2 == 1});
    return 0;
}
