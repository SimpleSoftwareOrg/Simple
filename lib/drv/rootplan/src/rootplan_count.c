#include "lib/drv/rootplan/src/rootplan_internal.h"

static bool is_of_the_order(const rootplan *plan) {
    return plan->tries_it || plan->answer.state == ROOTANSWER_SERVING;
}

rootplan_mark rootplan_next_mark(const rootplan *plan) {
    const rootanswer *answer = &plan->answer;
    return (rootplan_mark){.number = answer->number, .tries = answer->tries + (is_of_the_order(plan) ? 1u : 0u),
                           .ends = answer->ends + (plan->own_end_booked ? 0u : 1u)};
}

void rootplan_marked(rootplan *plan, rootplan_wrote wrote) {
    const rootplan_mark mark = rootplan_next_mark(plan);
    plan->owes_mark = false;
    plan->book = wrote == ROOTPLAN_MARKED ? ROOTPLAN_IN_MARK : ROOTPLAN_UNCOUNTED;
    if (wrote != ROOTPLAN_NO_MARK) return;
    plan->answer.tries = mark.tries;
    plan->answer.ends = mark.ends;
    plan->own_end_booked = true;
    plan->book = ROOTPLAN_IN_ANSWER;
    plan->unwritten = true;
}

static uint64_t one_less(uint64_t count) {
    return count > 0 ? count - 1u : 0;
}

rootplan_book rootplan_takes_back(rootplan *plan) {
    const rootplan_book book = plan->book;
    plan->book = ROOTPLAN_UNCOUNTED;
    if (book != ROOTPLAN_IN_ANSWER) return book;
    if (is_of_the_order(plan)) plan->answer.tries = one_less(plan->answer.tries);
    plan->answer.ends = one_less(plan->answer.ends);
    plan->own_end_booked = false;
    return book;
}
