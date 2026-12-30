#include "lib/ds/relguard/tests/relguard_kit.h"

#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/relguard/relguard.h"

static relguard g_guard;

relguard *relguard_kit_guard_with(const relguard_rule *rule) {
    relguard_begin(&g_guard, rule, KIT_START_NS);
    return &g_guard;
}

relguard *relguard_kit_guard(void) {
    relguard_rule rule = relguard_usual();
    return relguard_kit_guard_with(&rule);
}

static relguard_answer count_one(relguard *guard, const char *name, relguard_side side, relguard_sum sum) {
    relguard_row row = {.side = side, .cases = sum.cases, .total = sum.total};
    memcpy(row.name, name, strlen(name));
    return relguard_count(guard, &row, KIT_START_NS);
}

relguard_answer relguard_kit_count(relguard *guard, const char *name, relguard_sum before, relguard_sum now) {
    (void)count_one(guard, name, RELGUARD_OLD, before);
    return count_one(guard, name, RELGUARD_NEW, now);
}

relguard_answer relguard_kit_took(relguard *guard, relguard_side side, uint32_t times, uint64_t step_ns) {
    relguard_answer answer = relguard_look(guard, KIT_START_NS);
    for (uint32_t index = 0; index < times; index++) answer = relguard_took(guard, side, step_ns, KIT_START_NS);
    return answer;
}

void relguard_kit_quiet(ctest_t *test, relguard_answer answer) {
    CHECK_EQ_U64(test, answer.word, RELGUARD_GO_ON);
    CHECK_EQ_U64(test, answer.reason, RELGUARD_NO_REASON);
}

void relguard_kit_stopped(ctest_t *test, relguard_answer answer, relguard_reason reason, relguard_kit_edge edge) {
    CHECK_EQ_U64(test, answer.word, RELGUARD_STOP);
    CHECK_EQ_U64(test, answer.reason, reason);
    CHECK_EQ_U64(test, answer.value, edge.value);
    CHECK_EQ_U64(test, answer.limit, edge.limit);
}
