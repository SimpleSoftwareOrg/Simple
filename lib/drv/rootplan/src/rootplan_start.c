#include <stddef.h>
#include <string.h>

#include "lib/drv/rootplan/src/rootplan_internal.h"

static const char ENDED_TWICE[] = "the program ended twice with this application";
static const char BEFORE_CANNOT[] = "the application before cannot start, or cannot read the event file any more";

static uint64_t larger(uint64_t left, uint64_t right) {
    return left > right ? left : right;
}

static bool is_open(const rootanswer *answer) {
    return answer->number > 0 && (answer->state == ROOTANSWER_TRYING || answer->state == ROOTANSWER_SERVING);
}

static void take_mark(rootanswer *answer, const rootplan_mark *mark) {
    const bool the_order_ended = answer->state == ROOTANSWER_TRYING && mark->tries > answer->tries;
    if (!the_order_ended) answer->ends = larger(answer->ends, mark->ends);
    if (is_open(answer)) answer->tries = larger(answer->tries, mark->tries);
    if (answer->state == ROOTANSWER_SERVING) answer->ends = answer->tries;
}

void rootplan_open(rootplan *plan, const rootanswer *answer, const rootplan_mark *mark) {
    memset(plan, 0, sizeof *plan);
    plan->answer = *answer;
    if (mark != NULL && mark->number == answer->number) take_mark(&plan->answer, mark);
    plan->used_up = is_open(&plan->answer) && plan->answer.tries >= ROOTPLAN_TRIES;
    if (plan->used_up) rootplan_state(plan, ROOTANSWER_REFUSED, ENDED_TWICE);
    plan->after = is_open(&plan->answer) ? plan->answer.number - 1u : plan->answer.number;
}

bool rootplan_can(const rootplan *plan, rootplan_source source) {
    if (plan->failed[source]) return false;
    if (source == ROOTPLAN_SERVED) return plan->answer.served[0] != '\0';
    return source != ROOTPLAN_RUNNING || plan->answer.running[0] != '\0';
}

bool rootplan_is_used_up(const rootplan *plan, const rootplan_order *order) {
    return plan->answer.state == ROOTANSWER_REFUSED && order->number <= plan->answer.number;
}

static rootplan_source other_than_running(const rootplan *plan, const rootplan_order *order) {
    const bool is_ordered = order != NULL && rootplan_can(plan, ROOTPLAN_ORDERED);
    const bool is_kept = order != NULL && rootplan_same(order->digest, plan->answer.running);
    const bool is_its_turn = is_ordered && (!rootplan_is_used_up(plan, order) || plan->answer.ends == ROOTPLAN_TRIES);
    if (is_its_turn && !is_kept) return ROOTPLAN_ORDERED;
    if (rootplan_can(plan, ROOTPLAN_SERVED)) return ROOTPLAN_SERVED;
    return is_ordered && !is_kept ? ROOTPLAN_ORDERED : ROOTPLAN_NOBODY;
}

static bool waits_for_a_start(const rootplan *plan, const rootplan_order *order) {
    if (plan->answer.state != ROOTANSWER_WAITS || order == NULL || order->number != plan->answer.number) return false;
    return rootplan_can(plan, ROOTPLAN_ORDERED);
}

rootplan_source rootplan_first(const rootplan *plan, const rootplan_order *order) {
    if (waits_for_a_start(plan, order)) return ROOTPLAN_ORDERED;
    if (rootplan_can(plan, ROOTPLAN_SERVED) && plan->answer.ends < ROOTPLAN_TRIES) return ROOTPLAN_SERVED;
    return rootplan_can(plan, ROOTPLAN_RUNNING) ? ROOTPLAN_RUNNING : other_than_running(plan, order);
}

rootplan_source rootplan_instead(const rootplan *plan, const rootplan_order *order) {
    return rootplan_same(plan->serving, plan->answer.running) ? other_than_running(plan, order) : ROOTPLAN_NOBODY;
}

void rootplan_fails(rootplan *plan, rootplan_source source) {
    plan->failed[source] = true;
}

static void takes_served(rootplan *plan) {
    rootplan_name(plan->serving, plan->answer.served);
    plan->begins_anew = true;
    plan->owes_mark = true;
}

static void takes_order(rootplan *plan, const rootplan_order *order) {
    rootplan_number(plan, order->number);
    if (rootplan_same(order->digest, plan->answer.served)) {
        plan->answer.tries = 0;
        rootplan_now_serves(plan, order->digest, plan->why);
        takes_served(plan);
        return;
    }
    rootplan_state(plan, ROOTANSWER_TRYING, "");
    rootplan_name(plan->serving, order->digest);
    plan->tries_it = true;
    plan->tried_at_start = true;
    plan->begins_anew = true;
    plan->owes_mark = plan->answer.running[0] != '\0' || plan->answer.served[0] != '\0';
}

static void goes_round(rootplan *plan, rootplan_source source, const rootplan_order *order) {
    if (source == ROOTPLAN_ORDERED && rootplan_is_used_up(plan, order)) plan->answer.ends = ROOTPLAN_TRIES + 1u;
    if (source == ROOTPLAN_SERVED && plan->answer.ends > ROOTPLAN_TRIES) plan->answer.ends = 0;
}

void rootplan_takes(rootplan *plan, rootplan_source source, const rootplan_order *order) {
    plan->why = "";
    goes_round(plan, source, order);
    if (source == ROOTPLAN_SERVED) takes_served(plan);
    if (source == ROOTPLAN_RUNNING) rootplan_name(plan->serving, plan->answer.running);
    if (source == ROOTPLAN_ORDERED) takes_order(plan, order);
}

void rootplan_takes_instead(rootplan *plan, rootplan_source source, const rootplan_order *order) {
    plan->why = BEFORE_CANNOT;
    rootplan_fails(plan, ROOTPLAN_RUNNING);
    goes_round(plan, source, order);
    if (source == ROOTPLAN_ORDERED || (order != NULL && rootplan_same(order->digest, plan->answer.served))) {
        takes_order(plan, order);
        return;
    }
    plan->answer.ends = 0;
    takes_served(plan);
}
