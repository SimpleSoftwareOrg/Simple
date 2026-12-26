#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/noticerule/noticerule.h"

enum { FEW = 7, KINDS = 6, NEAR = 4 };

typedef struct fuzz_input {
    uint64_t until;
    uint64_t now;
    uint32_t action;
    uint32_t may_claim;
    uint32_t answer;
    uint32_t facts;
    uint32_t choices;
    uint32_t proposal;
    uint32_t step;
    uint32_t way;
    uint32_t bits;
} fuzz_input;

static fuzz_input g_input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void bring_values_near(void) {
    if (g_input.bits % 2 == 0) return;
    g_input.now = g_input.until + g_input.now % NEAR - 1;
    g_input.action %= FEW;
    g_input.answer %= KINDS;
    g_input.choices %= KINDS;
    g_input.proposal %= FEW;
    g_input.step %= KINDS;
    g_input.way %= KINDS;
}

static bool any_fact_allowed(void) {
    bool allowed = false;
    for (uint32_t fact = 1; fact <= 4; fact *= 2) {
        bool given = g_input.facts / fact % 2 == 1;
        bool listed = g_input.may_claim / fact % 2 == 1;
        allowed = allowed || (given && listed);
    }
    return allowed;
}

static void check_level(const noticerule_row *row) {
    noticerule_loudness level = noticerule_level(row, g_input.facts, g_input.choices);
    bool news = g_input.action == 1 && g_input.choices == 0;
    require(level >= NOTICERULE_NOW && level <= NOTICERULE_NEWS);
    require((level == NOTICERULE_NOW) == any_fact_allowed());
    require(level == NOTICERULE_NOW || (level == NOTICERULE_NEWS) == news);
}

static void check_silence(const noticerule_entry *entry, bool can_undo) {
    noticerule_end end = noticerule_silence(entry, g_input.now);
    bool named = g_input.proposal >= 1 && g_input.proposal <= g_input.choices;
    bool over = g_input.until <= g_input.now;
    bool endless = g_input.until == 0;
    bool right = named && can_undo && !endless;
    require(end >= NOTICERULE_WAIT && end <= NOTICERULE_REFUSED);
    require((end == NOTICERULE_REFUSED) == (g_input.proposal != 0 && !right));
    require((end == NOTICERULE_TAKE) == (right && over));
    require(end != NOTICERULE_WAIT || !over);
    require(end != NOTICERULE_STAY || (g_input.proposal == 0 && over));
}

static void check_answer(const noticerule_row *row, const noticerule_entry *entry, bool can_undo) {
    static const uint32_t needs[KINDS] = {0, 1, 1, 3, 0, 0};
    uint32_t way = g_input.way < KINDS ? g_input.way : 0;
    bool usual = g_input.answer == 1 && needs[way] != 0;
    bool touched = g_input.answer == 2 && g_input.way == 2;
    bool lead_may = needs[way] != 3 || (g_input.step == 2 && can_undo);
    bool known = g_input.step >= 1 && g_input.step <= 4;
    bool counts = noticerule_counts(row, entry, (noticerule_step)g_input.step, (noticerule_way)g_input.way);
    require(counts == (known && lead_may && (usual || touched)));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    bring_values_near();
    bool said = g_input.bits / 2 % 2 == 1;
    bool can_undo = said && g_input.facts % 2 == 0;
    noticerule_row row = {.action = (noticerule_action)g_input.action, .may_claim = g_input.may_claim, .answer = (noticerule_way)g_input.answer};
    noticerule_entry entry = {g_input.until, g_input.facts, g_input.choices, g_input.proposal, said};
    check_level(&row);
    check_silence(&entry, can_undo);
    check_answer(&row, &entry, can_undo);
    return 0;
}
