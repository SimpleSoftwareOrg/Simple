#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/checkpick/checkpick.h"

enum { ROWS = 24, STATES = 6, FEW = 8, PER_EDIT = 1000, SURE = 1000000 };

typedef struct fuzz_row {
    uint64_t number;
    uint32_t expected_ms;
    uint32_t share;
    uint32_t chance;
    uint8_t state;
    uint8_t guards;
    uint8_t near;
    uint8_t spare;
} fuzz_row;

typedef struct fuzz_input {
    uint64_t random;
    uint32_t budget_ms;
    uint32_t count;
    fuzz_row rows[ROWS];
} fuzz_input;

typedef struct expected_row {
    checkpick_reason reason;
    uint32_t place;
} expected_row;

static fuzz_input g_input;
static checkpick_check g_checks[ROWS];
static expected_row g_expected[ROWS];
static checkpick_answer g_answer;
static checkpick_answer g_again;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void read_checks(void) {
    for (uint32_t row = 0; row < g_input.count; row++) {
        fuzz_row *given = &g_input.rows[row];
        bool near = given->near % 4 != 0;
        g_checks[row] = (checkpick_check){.number = near ? given->number % FEW : given->number,
                                          .state = (checkrule_state)(given->state % STATES),
                                          .expected_ms = near ? given->expected_ms % FEW : given->expected_ms,
                                          .share = near ? given->share % (PER_EDIT + 2) : given->share,
                                          .chance = near ? given->chance % FEW : given->chance,
                                          .is_protected = given->guards % 4 == 0};
    }
}

static uint64_t mixed(uint64_t value) {
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9u;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebu;
    return value ^ (value >> 31);
}

static checkpick_reason reason_alone(const checkpick_check *check) {
    uint64_t draw = mixed(mixed(g_input.random + 0x9e3779b97f4a7c15u) + check->number) % PER_EDIT;
    if (check->state == CHECKRULE_REMOVED) return CHECKPICK_REMOVED;
    if (!check->is_protected && check->state == CHECKRULE_TRIAL) return CHECKPICK_TRIAL;
    if (check->is_protected || check->state != CHECKRULE_DRAWN) return CHECKPICK_ALWAYS;
    return draw < check->share ? CHECKPICK_DRAWN : CHECKPICK_NOT_DRAWN;
}

static uint32_t kind_of(checkpick_reason reason) {
    if (reason == CHECKPICK_ALWAYS || reason == CHECKPICK_DRAWN) return 0;
    return reason == CHECKPICK_TRIAL ? 1 : 2;
}

static uint64_t says(const checkpick_check *check, const checkpick_check *other) {
    uint64_t chance = check->chance == 0 || check->chance > SURE ? SURE : check->chance;
    return chance * other->expected_ms;
}

static bool before(uint32_t left, uint32_t right) {
    const checkpick_check *one = &g_checks[left];
    const checkpick_check *other = &g_checks[right];
    uint32_t left_kind = kind_of(g_expected[left].reason);
    uint32_t right_kind = kind_of(g_expected[right].reason);
    if (left_kind != right_kind) return left_kind < right_kind;
    if ((one->expected_ms == 0) != (other->expected_ms == 0)) return other->expected_ms == 0;
    if (says(one, other) != says(other, one)) return says(one, other) > says(other, one);
    return one->number != other->number ? one->number < other->number : left < right;
}

static void place_all(void) {
    for (uint32_t row = 0; row < g_input.count; row++) {
        g_expected[row].place = 0;
        for (uint32_t other = 0; other < g_input.count; other++) g_expected[row].place += before(other, row) ? 1u : 0u;
    }
}

static uint64_t real_time(void) {
    uint64_t whole = 0;
    for (uint32_t row = 0; row < g_input.count; row++) {
        g_expected[row].reason = reason_alone(&g_checks[row]);
        whole += kind_of(g_expected[row].reason) == 0 ? g_checks[row].expected_ms : 0;
    }
    return whole;
}

static uint64_t give_room(uint64_t whole) {
    for (uint32_t place = 0; place < g_input.count; place++) {
        for (uint32_t row = 0; row < g_input.count; row++) {
            uint64_t more = g_checks[row].expected_ms;
            if (g_expected[row].place != place || g_expected[row].reason != CHECKPICK_TRIAL) continue;
            if (more == 0 || whole + more > g_input.budget_ms) g_expected[row].reason = CHECKPICK_NO_ROOM;
            else whole += more;
        }
    }
    return whole;
}

static void check_answer(uint64_t real, uint64_t whole) {
    uint32_t picked = 0;
    for (uint32_t row = 0; row < g_input.count; row++) {
        checkpick_pick pick = g_answer.picks[g_expected[row].place];
        require(pick.row == row && pick.reason == g_expected[row].reason);
        picked += kind_of(pick.reason) < 2 ? 1u : 0u;
    }
    require(g_answer.picked == picked && g_answer.left_out == g_input.count - picked);
    require(g_answer.expected_ms == whole && g_answer.over_budget == (real > g_input.budget_ms));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    checkpick_question question = {.checks = g_checks};
    uint64_t real = 0;
    uint64_t whole = 0;
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    g_input.count %= ROWS + 1;
    if (g_input.random % 4 != 0) g_input.budget_ms %= FEW * FEW;
    question.random = g_input.random;
    question.count = g_input.count;
    question.budget_ms = g_input.budget_ms;
    read_checks();
    require(checkpick_choose(&question, &g_answer) && checkpick_choose(&question, &g_again));
    require(memcmp(&g_answer, &g_again, sizeof g_answer) == 0);
    real = real_time();
    place_all();
    whole = give_room(real);
    place_all();
    check_answer(real, whole);
    return 0;
}
