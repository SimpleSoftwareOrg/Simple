#include "lib/drv/rootplan/src/rootplan_internal.h"

static const char CANNOT_START[] = "it cannot start";

static bool is_only_one(const rootplan *plan) {
    return plan->answer.running[0] == '\0' && plan->answer.served[0] == '\0';
}

bool rootplan_gives_up(rootplan *plan, const ports_kfs_t *data) {
    if (is_only_one(plan)) return false;
    if (!plan->tried_at_start) return plan->book != ROOTPLAN_UNCOUNTED || !rootplan_same(plan->serving, plan->answer.running);
    plan->tried_at_start = false;
    rootplan_refuses(plan, CANNOT_START);
    if (rootplan_keep(plan, data)) plan->unwritten = !rootplan_unmark(data);
    return rootplan_can(plan, ROOTPLAN_SERVED) || rootplan_can(plan, ROOTPLAN_RUNNING);
}
