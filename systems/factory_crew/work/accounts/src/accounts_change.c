#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_crew/work/accounts/src/accounts_glue.h"

typedef struct change_range {
    uint8_t what;
    uint8_t low;
    uint16_t high;
} change_range;

static const change_range ranges[CREW_ASK_CLOSE + 1] = {
    [CREW_ASK_GOAL] = {CREW_CHANGED_GOAL, 0, CREW_WHOLE_MILLI},
    [CREW_ASK_RESERVE] = {CREW_CHANGED_RESERVE, 0, CREW_WHOLE_MILLI},
    [CREW_ASK_RUNS] = {CREW_CHANGED_RUNS, 1, CREW_RUNS_MOST},
    [CREW_ASK_WORD] = {CREW_CHANGED_WORD, CREW_NO_WORD, CREW_WORD_MORE},
    [CREW_ASK_CLOSE] = {CREW_CHANGED_CLOSED, 0, 0},
};

bool accounts_is_ahead(int64_t until_us, const ev_head *head) {
    return until_us == 0 || until_us > head->time_us;
}

uint8_t accounts_change(const accounts_turn *turn, const accounts_request *request) {
    const crew_asked *asked = request->asked;
    const change_range *range = &ranges[asked->what];
    crew_account_changed changed = {.account = request->row->number, .person = asked->person, .what = range->what};
    if (asked->value < range->low || asked->value > range->high) return CREW_BAD_VALUE;
    changed.value = asked->value & UINT32_MAX;
    if (asked->what == CREW_ASK_WORD && asked->value != CREW_NO_WORD) changed.until_us = asked->until_us;
    if (!accounts_is_ahead(changed.until_us, turn->head)) return CREW_BAD_VALUE;
    if (accounts_emit_changed(turn->out, &changed)) accounts_book_on_changed(turn->after, turn->head, &changed);
    return CREW_DONE;
}

void accounts_send_lent(const accounts_turn *turn, const crew_account_lent *lent) {
    if (accounts_emit_lent(turn->out, lent)) accounts_book_on_lent(turn->after, turn->head, lent);
}

uint8_t accounts_lend(const accounts_turn *turn, const accounts_request *request) {
    const crew_asked *asked = request->asked;
    crew_account_lent lent = {.account = request->row->number, .owner = asked->person, .person = asked->second,
                              .goal = asked->value, .until_us = asked->until_us, .state = CREW_LENT};
    if (lent.person == lent.owner || !accounts_is_ahead(lent.until_us, turn->head)) return CREW_BAD_VALUE;
    if (accounts_loan_place(turn->after, &lent) == NULL) return CREW_FULL;
    accounts_send_lent(turn, &lent);
    return CREW_DONE;
}

uint8_t accounts_take_back(const accounts_turn *turn, const accounts_request *request) {
    const crew_asked *asked = request->asked;
    crew_account_lent lent = {.account = request->row->number, .owner = asked->person, .person = asked->second,
                              .goal = asked->value, .state = CREW_TAKEN_BACK};
    const accounts_loan *loan = accounts_find_loan(turn->after, &lent);
    if (loan == NULL) return CREW_NOT_FOUND;
    lent.until_us = loan->until_us;
    accounts_send_lent(turn, &lent);
    return CREW_DONE;
}

uint8_t accounts_bind(const accounts_turn *turn, const accounts_request *request) {
    const crew_asked *asked = request->asked;
    const accounts_row *row = request->row;
    accounts_wish wish = {.goal = asked->second, .person = asked->person, .vendor = row->vendor};
    crew_account_bound bound = {.goal = wish.goal, .account = row->number, .person = wish.person, .vendor = wish.vendor};
    if ((asked->what == CREW_ASK_BIND) != (wish.goal != 0)) return CREW_BAD_VALUE;
    if (!accounts_rule_allows(turn->after, wish.goal, row)) return CREW_VENDOR_FORBIDS;
    if (accounts_binding_place(turn->after, &wish, turn->head->time_us) == NULL) return CREW_FULL;
    if (accounts_emit_bound(turn->out, &bound)) accounts_book_on_bound(turn->after, turn->head, &bound);
    return CREW_DONE;
}
