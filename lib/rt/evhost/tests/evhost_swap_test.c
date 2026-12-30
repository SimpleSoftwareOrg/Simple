#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/swap_kit.h"

enum { SWAPS = 1000, PER_SWAP = 6, SORTS = 4, VALUES = SWAPS * PER_SWAP, DRAIN_MOST = 100, TRIES_MOST = 50, VALUE_BASE = 1000 };

enum { SORT_REPLY = 0, SORT_ORDER = 1, SORT_EFFECT = 2, SORT_JOB = 3 };

typedef struct trail {
    uint8_t asked;
    uint8_t replied;
    uint8_t effected;
    uint8_t ordered;
    uint8_t taken;
    uint8_t done;
    uint8_t returned;
    uint8_t reply_given;
    uint8_t effect_given;
    uint8_t done_given;
} trail;

typedef struct ending {
    desk_tally front;
    work_sum back;
    uint64_t next[SWAP_SYSTEMS];
} ending;

static trail trails[VALUES];

static const trail wanted[SORTS] = {
    [SORT_REPLY] = {.asked = 1, .replied = 1, .reply_given = 1},
    [SORT_ORDER] = {.asked = 1, .ordered = 1, .taken = 1, .done = 1, .returned = 1, .replied = 1, .reply_given = 1, .done_given = 1},
    [SORT_EFFECT] = {.asked = 1, .effected = 1, .effect_given = 1},
    [SORT_JOB] = {.asked = 1, .done = 1, .returned = 1, .replied = 1, .reply_given = 1, .done_given = 1},
};

static uint64_t value_in(const unsigned char *payload) {
    pair_note note;
    memcpy(&note, payload, sizeof note);
    return note.value - VALUE_BASE;
}

static bool deliver_counted(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    uint64_t value;
    (void)outlet;
    if (delivery->head.kind < PAIR_SUBSYSTEM_BASE) return true;
    value = value_in(delivery->payload);
    if (value >= VALUES) return true;
    if (delivery->system == BACK) trails[value].done_given++;
    if (delivery->system == FRONT && delivery->head.kind == DESK_REPLY) trails[value].reply_given++;
    if (delivery->system == FRONT && delivery->head.kind == DESK_EFFECT) trails[value].effect_given++;
    return true;
}

static void count_front(trail *seen, uint16_t kind) {
    if (kind == DESK_ASK) seen->asked++;
    if (kind == DESK_REPLY) seen->replied++;
    if (kind == DESK_EFFECT) seen->effected++;
    if (kind == DESK_ORDER) seen->ordered++;
    if (kind == FRONT_DONE) seen->returned++;
}

static void count_back(trail *seen, uint16_t kind) {
    if (kind == WORK_JOB) seen->asked++;
    if (kind == BACK_ORDER) seen->taken++;
    if (kind == WORK_DONE) seen->done++;
}

static bool count_record(void *context, const rawfile_record *record) {
    uint64_t value;
    (void)context;
    if ((record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) || record->head.kind < PAIR_SUBSYSTEM_BASE) return true;
    value = value_in(record->payload);
    if (value >= VALUES) return true;
    if (record->system == FRONT + 1) count_front(&trails[value], record->head.kind);
    if (record->system == BACK + 1) count_back(&trails[value], record->head.kind);
    return true;
}

static evhost_rc push_sort(uint64_t value) {
    static const uint16_t acts[SORTS] = {[SORT_REPLY] = ACT_REPLY, [SORT_ORDER] = ACT_ORDER, [SORT_EFFECT] = ACT_EFFECT};
    if (value % SORTS == SORT_JOB) return evhost_kit_job(VALUE_BASE + value);
    return evhost_kit_ask(VALUE_BASE + value, acts[value % SORTS]);
}

static bool push_until_taken(uint64_t value) {
    for (uint32_t tries = 0; tries < TRIES_MOST; tries++) {
        evhost_rc pushed = push_sort(value);
        if (pushed != EVHOST_FULL) return pushed == EVHOST_OK;
        if (evhost_run(&kit_host, NULL) != EVHOST_OK) return false;
    }
    return false;
}

static bool drained(void) {
    evhost_rc result = EVHOST_OK;
    for (uint32_t groups = 0; groups < DRAIN_MOST && result == EVHOST_OK; groups++) result = evhost_run(&kit_host, NULL);
    return result == EVHOST_IDLE;
}

static bool swapped_under_load(uint32_t turn) {
    uint32_t next = (turn + 1u) % SWAP_BOXES;
    for (uint32_t index = 0; index < PER_SWAP; index++) {
        if (!push_until_taken((uint64_t)turn * PER_SWAP + index)) return false;
    }
    for (uint32_t groups = 0; groups < turn % 3u; groups++) {
        if (evhost_run(&kit_host, NULL) != EVHOST_OK) return false;
    }
    swap_kit_make(next);
    if (!evhost_has_input(&kit_host) && turn % 3u == 0) return false;
    if (swap_kit_to(next) != EVHOST_OK) return false;
    swap_kit_break(turn % SWAP_BOXES);
    return true;
}

static bool opened(uint32_t number) {
    static evhost_config config;
    config = swap_kit_config(number);
    config.outlet.deliver = deliver_counted;
    return evhost_kit_open(&config, NULL) == EVHOST_OK;
}

static void keep_ending(ending *end) {
    uint32_t bytes = 0;
    memset(end, 0, sizeof *end);
    memcpy(&end->front, evhost_state(&kit_host, FRONT, evhost_selector(&kit_host, FRONT, "desk.tally"), &bytes), sizeof end->front);
    memcpy(&end->back, evhost_state(&kit_host, BACK, evhost_selector(&kit_host, BACK, "work.sum"), &bytes), sizeof end->back);
    for (uint16_t system = 0; system < SWAP_SYSTEMS; system++) end->next[system] = evhost_next_seq(&kit_host, system);
}

static uint32_t wrong_trails(void) {
    uint32_t wrong = 0;
    for (uint32_t value = 0; value < VALUES; value++) {
        if (memcmp(&trails[value], &wanted[value % SORTS], sizeof trails[value]) != 0) wrong++;
    }
    return wrong;
}

static void start(uint32_t number) {
    evhost_kit_reset();
    memset(trails, 0, sizeof trails);
    swap_kit_make(number);
}

static void the_file_says_the_same(ctest_t *test, uint32_t number) {
    static ending live;
    static ending again;
    keep_ending(&live);
    evhost_close(&kit_host);
    CHECK(test, opened(number));
    if (!evhost_is_open(&kit_host)) return;
    keep_ending(&again);
    live.front.starts++;
    live.back.starts++;
    live.next[FRONT]++;
    live.next[BACK]++;
    CHECK_EQ_MEM(test, &live, sizeof live, &again, sizeof again);
}

static void t_a_thousand_swaps_under_load_lose_nothing_and_do_nothing_twice(ctest_t *test) {
    uint32_t turns = 0;
    start(0);
    CHECK(test, opened(0));
    while (turns < SWAPS && swapped_under_load(turns)) turns++;
    CHECK_EQ_U64(test, turns, SWAPS);
    CHECK(test, drained());
    CHECK_EQ_I64(test, evhost_scan(&kit_host, count_record, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, wrong_trails(), 0);
    if (evhost_is_open(&kit_host)) the_file_says_the_same(test, SWAPS % SWAP_BOXES);
}

static void t_only_the_swapped_system_gets_new_memory(ctest_t *test) {
    work_sum back;
    desk_tally front;
    start(0);
    CHECK(test, opened(0));
    for (uint64_t value = 0; value < PER_SWAP; value++) CHECK(test, push_until_taken(value));
    CHECK(test, drained());
    back = *pair_back_state();
    front = swap_boxes[0].state.tally;
    swap_kit_make(1);
    CHECK_EQ_I64(test, swap_kit_to(1), EVHOST_OK);
    CHECK_EQ_MEM(test, pair_back_state(), sizeof back, &back, sizeof back);
    CHECK_EQ_MEM(test, &swap_boxes[1].state.tally, sizeof front, &front, sizeof front);
    CHECK(test, swap_boxes[1].state.rules.row == &swap_boxes[1].row);
    CHECK_EQ_U64(test, evhost_starts(&kit_host), 1);
}

static void t_a_part_that_moved_inside_the_state_is_found_by_its_name(ctest_t *test) {
    desk_tally kept;
    uint32_t bytes = 0;
    start(0);
    CHECK(test, opened(0));
    for (uint64_t value = 0; value < PER_SWAP; value++) CHECK(test, push_until_taken(value));
    CHECK(test, drained());
    kept = swap_boxes[0].state.tally;
    CHECK(test, kept.starts == 1 && kept.dones > 0);
    swap_kit_make(1);
    swap_kit_turn_state(1);
    CHECK_EQ_I64(test, swap_kit_to(1), EVHOST_OK);
    swap_kit_break(0);
    CHECK_EQ_MEM(test, evhost_state(&kit_host, FRONT, evhost_selector(&kit_host, FRONT, "desk.tally"), &bytes), sizeof kept, &kept, sizeof kept);
    CHECK(test, push_until_taken(PER_SWAP));
    CHECK(test, drained());
    CHECK(test, trails[PER_SWAP].effect_given == 1);
}

static void t_the_free_space_marks_are_those_of_the_new_version(ctest_t *test) {
    static evhost_config config;
    uint64_t before;
    uint64_t after;
    start(0);
    swap_kit_make(1);
    swap_boxes[1].system.step_bytes = ROOMY_STEP_BYTES;
    config = swap_kit_config(0);
    config.reserve_bytes = swap_kit_reserve(&swap_boxes[1].application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    before = kit_host.step_mark;
    CHECK_EQ_I64(test, swap_kit_to(1), EVHOST_OK);
    after = kit_host.step_mark;
    CHECK_EQ_U64(test, after - before, ROOMY_STEP_BYTES - PAIR_STEP_BYTES);
    evhost_close(&kit_host);
    CHECK(test, opened(1));
    CHECK_EQ_U64(test, kit_host.step_mark, after);
}

static void t_without_digests_no_record_is_written(ctest_t *test) {
    evhost_config config;
    evhost_swap_args args;
    start(0);
    swap_kit_make(1);
    config = evhost_kit_config(&swap_boxes[0].application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_kit_ask(1, ACT_ORDER), EVHOST_OK);
    args = swap_kit_args(1);
    CHECK_EQ_I64(test, evhost_swap(&kit_host, &args, NULL), EVHOST_ARG);
    args.codes = NULL;
    CHECK_EQ_I64(test, evhost_swap(&kit_host, &args, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK(test, kit_states_match());
    CHECK_EQ_U64(test, kit_count_kind(kit_walk(), FRONT, EV_KIND_VERSION), 0);
}

static bool points_into(const void *start_of, size_t bytes, const void *target, size_t size) {
    uintptr_t low = (uintptr_t)target;
    for (size_t offset = 0; offset + sizeof low <= bytes; offset += sizeof low) {
        uintptr_t word;
        memcpy(&word, (const unsigned char *)start_of + offset, sizeof word);
        if (word >= low && word < low + size) return true;
    }
    return false;
}

static void t_no_address_of_the_old_version_is_left(ctest_t *test) {
    static evlink_head heads[EVLINK_AHEAD_MAX];
    evhost_config config;
    evplan_tables tables;
    start(0);
    memset(heads, 0, sizeof heads);
    config = swap_kit_config(0);
    config.outlet.deliver = deliver_counted;
    config.head_rows = heads;
    config.head_cap = EVLINK_AHEAD_MAX;
    CHECK_EQ_I64(test, evhost_kit_open(&config, NULL), EVHOST_OK);
    CHECK(test, points_into(&kit_host, sizeof kit_host, &swap_boxes[0], sizeof swap_boxes[0]));
    CHECK(test, points_into(heads, sizeof heads, &swap_boxes[0], sizeof swap_boxes[0]));
    swap_kit_make(1);
    CHECK_EQ_I64(test, swap_kit_to(1), EVHOST_OK);
    tables = kit_host.config.tables;
    CHECK(test, !points_into(&kit_host, sizeof kit_host, &swap_boxes[0], sizeof swap_boxes[0]));
    CHECK(test, !points_into(heads, sizeof heads, &swap_boxes[0], sizeof swap_boxes[0]));
    CHECK(test, !points_into(tables.kinds, sizeof *tables.kinds * tables.kind_cap, &swap_boxes[0], sizeof swap_boxes[0]));
    CHECK(test, !points_into(tables.instances, sizeof *tables.instances * tables.instance_cap, &swap_boxes[0], sizeof swap_boxes[0]));
    CHECK(test, !points_into(&swap_boxes[1], sizeof swap_boxes[1], &swap_boxes[0], sizeof swap_boxes[0]));
}

CTEST_SUITE("evhost_swap",
            {"a_thousand_swaps_under_load_lose_nothing_and_do_nothing_twice", t_a_thousand_swaps_under_load_lose_nothing_and_do_nothing_twice},
            {"only_the_swapped_system_gets_new_memory", t_only_the_swapped_system_gets_new_memory},
            {"a_part_that_moved_inside_the_state_is_found_by_its_name", t_a_part_that_moved_inside_the_state_is_found_by_its_name},
            {"the_free_space_marks_are_those_of_the_new_version", t_the_free_space_marks_are_those_of_the_new_version},
            {"without_digests_no_record_is_written", t_without_digests_no_record_is_written},
            {"no_address_of_the_old_version_is_left", t_no_address_of_the_old_version_is_left})
