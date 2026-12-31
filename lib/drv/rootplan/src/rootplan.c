#include "lib/drv/rootplan/rootplan.h"

#include <string.h>

#include "lib/drv/rootplan/src/rootplan_internal.h"

static const char ALREADY[] = "this application runs already";

bool rootplan_same(const char *left, const char *right) {
    return left[0] != '\0' && strncmp(left, right, ROOTANSWER_HEX_BYTES) == 0;
}

void rootplan_name(char *into, const char *digest) {
    memcpy(into, digest, ROOTANSWER_HEX_BYTES);
    into[ROOTANSWER_HEX_BYTES] = '\0';
}

void rootplan_state(rootplan *plan, rootanswer_state state, const char *sentence) {
    plan->answer.state = state;
    rootanswer_say(&plan->answer, sentence);
    plan->tries_it = false;
    plan->unwritten = true;
}

void rootplan_forget_served(rootplan *plan) {
    if (plan->answer.served[0] == '\0') return;
    plan->answer.served[0] = '\0';
    plan->answer.ends = 0;
    plan->unwritten = true;
}

void rootplan_now_serves(rootplan *plan, const char *digest, const char *sentence) {
    rootplan_state(plan, ROOTANSWER_SERVING, sentence);
    rootplan_name(plan->answer.served, digest);
    plan->answer.ends = plan->answer.tries;
}

void rootplan_number(rootplan *plan, uint64_t number) {
    const bool again = plan->answer.number == number && plan->answer.state != ROOTANSWER_REFUSED;
    if (!again) plan->answer.tries = 0;
    plan->answer.number = number;
    plan->after = number;
}

static bool is_kept(const rootplan *plan) {
    return rootplan_same(plan->serving, plan->answer.running);
}

static void settled_at_start(rootplan *plan) {
    if (is_kept(plan)) {
        rootplan_forget_served(plan);
        rootplan_state(plan, ROOTANSWER_KEPT, plan->why);
    } else {
        rootplan_now_serves(plan, plan->serving, plan->why);
    }
    plan->answer.place = (rootanswer_place){.offset = 0};
}

void rootplan_serves(rootplan *plan, uint64_t now_ms) {
    const bool first = plan->answer.running[0] == '\0';
    if (plan->tried_at_start) settled_at_start(plan);
    plan->tried_at_start = false;
    if (plan->begins_anew) plan->keep_ms = now_ms + ROOTPLAN_KEEP_MS;
    plan->begins_anew = false;
    if (is_kept(plan)) rootplan_forget_served(plan);
    if (is_kept(plan) || (!first && now_ms < plan->keep_ms)) return;
    rootplan_name(plan->answer.running, plan->serving);
    rootplan_forget_served(plan);
    if (plan->answer.state == ROOTANSWER_SERVING || first) plan->answer.state = ROOTANSWER_KEPT;
    plan->unwritten = true;
}

static rootplan_sight has_it(rootplan *plan, uint64_t number) {
    plan->owes_mark = !is_kept(plan) && number != plan->answer.number;
    rootplan_number(plan, number);
    if (is_kept(plan)) rootplan_state(plan, ROOTANSWER_KEPT, ALREADY);
    else rootplan_now_serves(plan, plan->serving, ALREADY);
    return ROOTPLAN_HAS_IT;
}

rootplan_sight rootplan_sees(rootplan *plan, const rootplan_order *order, uint64_t now_ms) {
    const bool is_way_back = rootplan_same(order->digest, plan->answer.running);
    if (rootplan_same(order->digest, plan->serving)) return has_it(plan, order->number);
    if (!is_kept(plan) && now_ms < plan->keep_ms && !is_way_back) return ROOTPLAN_LEAVES;
    rootplan_number(plan, order->number);
    rootplan_state(plan, ROOTANSWER_TRYING, "");
    plan->tries_it = true;
    plan->owes_mark = true;
    return ROOTPLAN_TRIES_IT;
}

bool rootplan_wants_back(rootplan *plan, const rootplan_order *order) {
    if (!is_kept(plan) || !rootplan_same(order->digest, plan->serving)) return false;
    rootplan_number(plan, order->number);
    return true;
}

void rootplan_refuses(rootplan *plan, const char *sentence) {
    rootplan_state(plan, ROOTANSWER_REFUSED, sentence);
}

static void switches(rootplan *plan, const rootplan_ended *how) {
    rootplan_name(plan->serving, how->digest);
    plan->begins_anew = true;
    if (!is_kept(plan)) {
        rootplan_now_serves(plan, how->digest, how->sentence);
        return;
    }
    rootplan_forget_served(plan);
    rootplan_state(plan, ROOTANSWER_KEPT, how->sentence);
}

static void waits_for_a_start(rootplan *plan, const char *sentence) {
    if (plan->book == ROOTPLAN_IN_ANSWER && plan->answer.tries > 0) plan->answer.tries--;
    rootplan_state(plan, ROOTANSWER_WAITS, sentence);
}

void rootplan_ends(rootplan *plan, const rootplan_ended *how) {
    const bool waits = how->end == ROOTPLAN_AT_START && !rootplan_same(how->digest, plan->serving);
    if (how->end == ROOTPLAN_SWITCHED) switches(plan, how);
    else if (waits) waits_for_a_start(plan, how->sentence);
    else rootplan_state(plan, how->end == ROOTPLAN_CAME_BACK ? ROOTANSWER_KEPT : ROOTANSWER_REFUSED, how->sentence);
}
