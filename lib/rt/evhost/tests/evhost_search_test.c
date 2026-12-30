#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/src/evhost_internal.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/pair.h"

enum { ROUNDS = 30, ACTS = 4, STEPS_MOST = 512, RUNS_MOST = 20000, QUIET = 3000, ANSWERS_MOST = 64, ONE_RECORD = 1 };

typedef struct step_key {
    uint16_t system;
    uint16_t kind;
    rawfile_type type;
    uint64_t seq;
    uint64_t value;
    uint64_t origin;
} step_key;

typedef struct played {
    step_key steps[STEPS_MOST];
    uint32_t count;
    uint32_t delivered;
    uint32_t empty_runs;
} played;

static const uint16_t acts[ACTS] = {ACT_ORDER, ACT_EFFECT, ACT_QUIET, ACT_REPLY};

static bool drain_with(uint64_t cost, uint32_t *empty) {
    for (uint32_t runs = 0; runs < RUNS_MOST; runs++) {
        evhost_ran ran;
        evhost_rc result = evhost_run_within(&kit_host, &ran, cost);
        if (result == EVHOST_IDLE) return true;
        if (result != EVHOST_OK) return false;
        *empty += ran.steps == 0;
    }
    return false;
}

static bool traffic(uint64_t cost, played *out) {
    for (uint64_t round = 0; round < ROUNDS; round++) {
        if (evhost_kit_ask(round, acts[round % ACTS]) != EVHOST_OK || evhost_kit_job(round) != EVHOST_OK) return false;
        if (evhost_kit_ask(round, ACT_ORDER) != EVHOST_OK || !drain_with(cost, &out->empty_runs)) return false;
        simclock_advance(&kit_clock, 1);
    }
    return true;
}

static uint64_t record_at(uint32_t count, uint64_t offset) {
    uint32_t place = 0;
    for (uint32_t index = 0; index < count && kit_records[index].offset < offset; index++) {
        place += kit_records[index].type == RAWFILE_EVENT || kit_records[index].type == RAWFILE_RECEIVED;
    }
    return place;
}

static void keep_steps(played *out) {
    uint32_t count = kit_walk();
    out->count = 0;
    for (uint32_t index = 0; index < count && out->count < STEPS_MOST; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) continue;
        out->steps[out->count] = (step_key){.system = record->system, .kind = record->kind, .type = record->type, .seq = record->seq,
                                            .value = record->value, .origin = record_at(count, record->origin.offset)};
        out->count++;
    }
    out->delivered = kit_outlet.count;
}

static bool play(uint64_t cost, played *out) {
    memset(out, 0, sizeof *out);
    evhost_kit_reset();
    if (kit_open_app(&pair_application) != EVHOST_OK || !traffic(cost, out)) return false;
    evhost_close(&kit_host);
    if (kit_open_app(&pair_application) != EVHOST_OK || !drain_with(cost, &out->empty_runs)) return false;
    keep_steps(out);
    return kit_states_match();
}

static uint32_t steps_apart(const played *left, const played *right) {
    uint32_t apart = left->count != right->count;
    for (uint32_t index = 0; index < left->count && index < right->count; index++) {
        const step_key *one = &left->steps[index];
        const step_key *two = &right->steps[index];
        apart += one->system != two->system || one->kind != two->kind || one->type != two->type;
        apart += one->seq != two->seq || one->value != two->value || one->origin != two->origin;
    }
    return apart;
}

static void t_a_search_in_turns_changes_no_step(ctest_t *test) {
    static const uint64_t costs[] = {ONE_RECORD, 5000, 10000, 20000, 50000};
    static played whole;
    static played cut;
    CHECK(test, play(UINT64_MAX, &whole));
    CHECK(test, whole.count > ROUNDS * 4u);
    CHECK(test, whole.count < STEPS_MOST);
    CHECK_EQ_U64(test, whole.empty_runs, 0);
    for (uint32_t index = 0; index < sizeof costs / sizeof costs[0]; index++) {
        CHECK(test, play(costs[index], &cut));
        CHECK_EQ_U64(test, steps_apart(&whole, &cut), 0);
        CHECK_EQ_U64(test, cut.delivered, whole.delivered);
        CHECK(test, index > 0 || cut.empty_runs > ROUNDS);
    }
}

static bool far_behind(void) {
    evhost_kit_reset();
    if (kit_open_app(&pair_application) != EVHOST_OK) return false;
    for (uint32_t index = 0; index < QUIET; index++) {
        if (evhost_kit_ask(index, ACT_QUIET) != EVHOST_OK || evhost_run(&kit_host, NULL) != EVHOST_OK) return false;
    }
    if (kit_drain(NULL) != EVHOST_IDLE) return false;
    kit_host.links.targets[BACK].next = RAWFILE_HEADER_BYTES;
    kit_host.links.targets[BACK].seek = 0;
    return true;
}

static void t_a_long_search_leaves_room_for_answers(ctest_t *test) {
    evhost_ran ran = {.steps = 1};
    uint32_t answers = 0;
    CHECK(test, far_behind());
    CHECK_EQ_I64(test, evhost_kit_ask(1, ACT_QUIET), EVHOST_OK);
    while (answers < ANSWERS_MOST && evhost_run(&kit_host, &ran) == EVHOST_OK && ran.steps == 0) {
        CHECK(test, evhost_searching(&kit_host));
        answers++;
    }
    CHECK(test, answers <= evhost_search_runs(evhost_synced_end(&kit_host)));
    CHECK(test, answers >= 1);
    CHECK_EQ_U64(test, ran.steps, 1);
    CHECK(test, !evhost_searching(&kit_host));
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
}

static void t_the_host_says_whether_a_search_is_open(ctest_t *test) {
    evhost_kit_reset();
    CHECK(test, !evhost_searching(NULL) && !evhost_searching(&kit_host));
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK(test, evhost_searching(&kit_host));
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
    CHECK(test, !evhost_searching(&kit_host));
    CHECK_EQ_I64(test, evhost_kit_ask(1, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run_within(&kit_host, NULL, ONE_RECORD), EVHOST_OK);
    CHECK(test, evhost_searching(&kit_host));
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK(test, !evhost_searching(&kit_host));
    evhost_close(&kit_host);
    CHECK(test, !evhost_searching(&kit_host));
}

static void t_a_start_searches_nothing_old(ctest_t *test) {
    evhost_ran ran = {.steps = 0};
    CHECK(test, far_behind());
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK(test, kit_host.links.targets[BACK].next < kit_host.links.targets[BACK].seek);
    CHECK_EQ_I64(test, evhost_kit_ask(1, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run_within(&kit_host, &ran, 8u * EVHOST_FOLD_RECORD_COST), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, 1);
}

CTEST_SUITE("evhost_search", {"a_search_in_turns_changes_no_step", t_a_search_in_turns_changes_no_step},
            {"a_long_search_leaves_room_for_answers", t_a_long_search_leaves_room_for_answers},
            {"the_host_says_whether_a_search_is_open", t_the_host_says_whether_a_search_is_open},
            {"a_start_searches_nothing_old", t_a_start_searches_nothing_old})
