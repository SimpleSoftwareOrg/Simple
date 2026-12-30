#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/waitrule/waitrule.h"

enum { NEAR_S = 4000, FEW = 6, NINE_MINUTES = 540, MARGIN = 30, MINUTE = 60 };

typedef struct fuzz_input {
    uint32_t margin_s;
    uint32_t hold_most_s;
    uint32_t usual_warm_s;
    uint32_t rest_after_s;
    uint32_t stills_most;
    uint32_t warm_s;
    uint32_t held_s;
    uint32_t waited_s;
    uint32_t expected_s;
    uint32_t stills;
    uint32_t bits;
} fuzz_input;

static fuzz_input g_input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool usual_numbers(void) { return g_input.bits % 2 == 1; }

static waitrule_rule rule_of_input(void) {
    if (usual_numbers()) return waitrule_usual();
    return (waitrule_rule){g_input.margin_s, g_input.hold_most_s, g_input.usual_warm_s, g_input.rest_after_s, g_input.stills_most};
}

static uint32_t seconds_of(uint32_t value) { return usual_numbers() ? value % NEAR_S : value; }

static waitrule_wait wait_of_input(void) {
    return (waitrule_wait){.warm_s = seconds_of(g_input.warm_s),
                           .held_s = seconds_of(g_input.held_s),
                           .waited_s = seconds_of(g_input.waited_s),
                           .expected_s = seconds_of(g_input.expected_s),
                           .stills = usual_numbers() ? g_input.stills % FEW : g_input.stills,
                           .can_go_on = g_input.bits / 2 % 2 == 1};
}

static int64_t plain_warm(const waitrule_rule *rule, const waitrule_wait *wait) {
    int64_t margin = rule->margin_s;
    int64_t warm = wait->warm_s;
    if (warm == 0 || warm < 2 * margin) warm = rule->usual_warm_s;
    return warm;
}

static int64_t plain_hold(const waitrule_rule *rule, int64_t warm) {
    int64_t margin = rule->margin_s;
    int64_t hold = warm - margin;
    if (hold > rule->hold_most_s) hold = rule->hold_most_s;
    if (hold < 1) hold = 1;
    return hold;
}

static waitrule_verdict plain_verdict(const waitrule_rule *rule, const waitrule_wait *wait) {
    int64_t warm = plain_warm(rule, wait);
    int64_t expected = wait->expected_s;
    bool over = wait->held_s >= plain_hold(rule, warm);
    bool fourth = warm <= rule->usual_warm_s && wait->stills >= rule->stills_most;
    if (wait->can_go_on && expected - wait->waited_s > rule->rest_after_s) return WAITRULE_REST;
    if (!over) return WAITRULE_HOLD;
    return wait->can_go_on && fourth ? WAITRULE_REST : WAITRULE_STILL;
}

static void check_same(const waitrule_rule *rule, const waitrule_wait *wait, waitrule_answer answer) {
    int64_t held = wait->held_s;
    int64_t left = plain_hold(rule, plain_warm(rule, wait)) - held;
    require(answer.verdict == plain_verdict(rule, wait));
    require(answer.hold_s == (answer.verdict == WAITRULE_HOLD ? left : 0));
    require(wait->can_go_on || answer.verdict != WAITRULE_REST);
}

static void check_hold(const waitrule_rule *rule, waitrule_wait wait, waitrule_answer answer) {
    if (answer.verdict != WAITRULE_HOLD) return;
    wait.held_s += answer.hold_s;
    require(answer.hold_s >= 1);
    require(wait.held_s == 1 || wait.held_s <= rule->hold_most_s);
    require(waitrule_ask(rule, &wait).verdict != WAITRULE_HOLD);
    if (!usual_numbers()) return;
    require(wait.held_s <= NINE_MINUTES);
    require(wait.warm_s < MINUTE || wait.held_s <= wait.warm_s - MARGIN);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    waitrule_rule rule;
    waitrule_wait wait;
    waitrule_answer answer;
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    rule = rule_of_input();
    wait = wait_of_input();
    answer = waitrule_ask(&rule, &wait);
    check_same(&rule, &wait, answer);
    check_hold(&rule, wait, answer);
    return 0;
}
