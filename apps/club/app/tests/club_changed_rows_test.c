#include <linux/perf_event.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/catalog/endpoints_complete.h"
#include "systems/front/system/front_system.h"
#include "systems/front/system/front_table.h"

enum { PARTS_MAX = 5, WORDS = 64, MIDDLE = 3, ADDED = 20, GROUPS_MAX = 400, HOST_TICKS = 40 };

extern int64_t syscall(int64_t number, ...);

typedef struct cost_sum {
    uint64_t open;
    uint64_t whole;
    uint64_t longest;
    uint64_t syncs_until_complete;
    uint64_t syncs;
    uint32_t groups;
    uint32_t ticks;
} cost_sum;

static ev_instance changed_instances[EV_MAX_INSTANCES];
static ev_subsystem changed_parts[PARTS_MAX];
static ev_system changed_front;
static const ev_system *changed_systems[CLUB_SYSTEMS];
static ev_application changed_application;
static declare_state changed_state;
static declare_action changed_actions[FRONT_ACTIONS];
static evhost_config changed_host;
static root_config changed_root;
static char words[WORDS];
static evhost alone;

static bool front_copied(void) {
    const ev_subsystem *serving = &front_system.subsystems[0];
    if (serving->instance_count > EV_MAX_INSTANCES || front_system.subsystem_count > PARTS_MAX) return false;
    memcpy(changed_instances, serving->instances, serving->instance_count * sizeof changed_instances[0]);
    memcpy(changed_parts, front_system.subsystems, front_system.subsystem_count * sizeof changed_parts[0]);
    changed_parts[0].instances = changed_instances;
    changed_front = front_system;
    changed_front.subsystems = changed_parts;
    for (uint16_t index = 0; index < serving->instance_count; index++) {
        if (changed_instances[index].module != &declare_module) continue;
        memcpy(&changed_state, changed_instances[index].initial, sizeof changed_state);
        changed_instances[index].initial = &changed_state;
        return changed_state.table.action_count == FRONT_ACTIONS;
    }
    return false;
}

static bool changed_club(void) {
    if (!front_copied()) return false;
    memcpy(changed_actions, changed_state.table.actions, sizeof changed_actions);
    changed_state.table.actions = changed_actions;
    memcpy(changed_systems, club_application.systems, sizeof changed_systems);
    changed_systems[CLUB_FRONT] = &changed_front;
    changed_application = club_application;
    changed_application.systems = changed_systems;
    changed_host = club_host;
    changed_host.application = &changed_application;
    changed_root = *club_sim_root(0);
    changed_root.host = &changed_host;
    return true;
}

static bool reworded_club(uint32_t rows) {
    if (!changed_club()) return false;
    (void)snprintf(words, sizeof words, "The first %u actions in other words.", (unsigned)rows);
    for (uint32_t row = 0; row < rows; row++) changed_actions[row].summary = words;
    return true;
}

static bool club_before_its_last_actions(void) {
    if (!changed_club()) return false;
    changed_state.table.action_count = FRONT_ACTIONS - ADDED;
    return true;
}

static bool club_with_a_retired_action(void) {
    if (!changed_club()) return false;
    changed_actions[MIDDLE] = (declare_action){.family = "", .name = "", .summary = "", .tool = ""};
    return true;
}

static bool complete_in(const evhost *host) {
    uint32_t bytes = 0;
    const endpoints_state *rows = evhost_state(host, CLUB_FRONT, evhost_selector(host, CLUB_FRONT, "endpoints.table"), &bytes);
    const declare_table *table = evhost_state(host, CLUB_FRONT, evhost_selector(host, CLUB_FRONT, "declare.table"), &bytes);
    return rows != NULL && table != NULL && endpoints_complete(rows, table);
}

static uint32_t sent_in_this_start(void) {
    uint32_t bytes = 0;
    uint32_t sent = 0;
    const declare_progress *progress = hostsim_state(&club_sim_host, CLUB_FRONT, "declare.progress", &bytes);
    for (uint32_t place = 0; progress != NULL && place < DECLARE_PLACES; place++) sent += progress->rows[place].current;
    return sent;
}

static void settles_in_its_start(ctest_t *test, const root_config *root, uint32_t rows) {
    uint64_t began = hostsim_now(&club_sim_host);
    club_sim_host.config.root = root;
    club_sim_host.job.config = root;
    CHECK_EQ_I64(test, hostsim_start(&club_sim_host), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_now(&club_sim_host), began);
    CHECK(test, complete_in(&club_sim_host.memory.host));
    CHECK_EQ_U64(test, sent_in_this_start(), rows);
    CHECK_EQ_I64(test, hostsim_settle(&club_sim_host), HOSTSIM_RUNNING);
    CHECK(test, club_sim_stopped());
}

static void t_every_number_of_changed_rows_settles_in_one_start(ctest_t *test) {
    const uint32_t numbers[] = {0, 1, 8, 9, 17, 193, FRONT_ACTIONS};
    CHECK(test, club_sim_fresh(club_sim_root(0)) && club_sim_stopped());
    for (uint32_t pick = 0; pick < sizeof numbers / sizeof numbers[0]; pick++) {
        CHECK(test, reworded_club(numbers[pick]));
        settles_in_its_start(test, &changed_root, numbers[pick]);
    }
    settles_in_its_start(test, club_sim_root(0), FRONT_ACTIONS);
}

static void t_actions_added_at_the_end_settle_in_one_start_and_back(ctest_t *test) {
    CHECK(test, club_before_its_last_actions());
    CHECK(test, club_sim_fresh(&changed_root) && club_sim_stopped());
    settles_in_its_start(test, club_sim_root(0), ADDED);
    settles_in_its_start(test, &changed_root, 0);
    settles_in_its_start(test, club_sim_root(0), 0);
}

static void t_a_retired_action_settles_in_one_start_and_back(ctest_t *test) {
    CHECK(test, club_with_a_retired_action());
    CHECK(test, club_sim_fresh(club_sim_root(0)) && club_sim_stopped());
    settles_in_its_start(test, &changed_root, 1);
    settles_in_its_start(test, club_sim_root(0), 1);
}

static int32_t cost_counter(void) {
    struct perf_event_attr wanted = {.type = PERF_TYPE_HARDWARE, .size = sizeof wanted, .config = PERF_COUNT_HW_INSTRUCTIONS,
                                     .exclude_kernel = 1u, .exclude_hv = 1u};
    return (int32_t)syscall(SYS_perf_event_open, &wanted, 0, -1, -1, 0);
}

static uint64_t counted(int32_t counter) {
    uint64_t now = 0;
    if (counter >= 0 && read(counter, &now, sizeof now) != (ssize_t)sizeof now) return 0;
    return now;
}

static bool ticked(void) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    for (uint16_t index = 0; index < front_system.input_count; index++) {
        evhost_input input = {.system = CLUB_FRONT, .kind = front_system.inputs[index].kind, .len = sizeof tick, .payload = &tick};
        if (front_system.inputs[index].entry == &clock_tick_entry) return evhost_push(&alone, &input) == EVHOST_OK;
    }
    return false;
}

static bool group_costed(int32_t counter, cost_sum *sum, uint64_t synced) {
    uint64_t before = counted(counter);
    evhost_rc result = evhost_run(&alone, NULL);
    uint64_t cost = counted(counter) - before;
    if (result == EVHOST_IDLE) return false;
    sum->longest = cost > sum->longest ? cost : sum->longest;
    sum->whole += cost;
    sum->groups++;
    if (sum->syncs_until_complete == 0u && complete_in(&alone)) sum->syncs_until_complete = club_sim_syncs() - synced;
    return result == EVHOST_OK && sum->groups < GROUPS_MAX;
}

static bool start_costed(int32_t counter, cost_sum *sum) {
    evhost_config config = club_sim_host.memory.hosting;
    uint64_t synced = club_sim_syncs();
    uint64_t before = counted(counter);
    config.application = &changed_application;
    config.lock = club_sim_host.world.lock;
    memset(sum, 0, sizeof *sum);
    memset(&alone, 0, sizeof alone);
    if (evhost_open(&alone, &config, NULL) != EVHOST_OK) return false;
    sum->open = counted(counter) - before;
    while (group_costed(counter, sum, synced)) continue;
    while (!complete_in(&alone) && sum->ticks < HOST_TICKS && ticked()) {
        sum->ticks++;
        while (group_costed(counter, sum, synced)) continue;
    }
    sum->syncs = club_sim_syncs() - synced;
    evhost_close(&alone);
    return true;
}

static void cost_of(ctest_t *test, int32_t counter, uint32_t rows) {
    cost_sum sum;
    CHECK(test, reworded_club(rows));
    CHECK(test, club_sim_fresh(club_sim_root(0)) && club_sim_stopped());
    CHECK(test, start_costed(counter, &sum));
    (void)fprintf(stderr, "changed %u: open and rt.started %llu, then %u groups with %llu, longest %llu instructions; "
                  "%llu syncs until complete, %llu in all, %u ticks\n",
                  (unsigned)rows, (unsigned long long)sum.open, (unsigned)sum.groups,
                  (unsigned long long)sum.whole, (unsigned long long)sum.longest,
                  (unsigned long long)sum.syncs_until_complete, (unsigned long long)sum.syncs, (unsigned)sum.ticks);
    CHECK_EQ_U64(test, sum.ticks, 0);
}

static void t_the_cost_of_a_start_with_changed_rows(ctest_t *test) {
    int32_t counter = cost_counter();
    if (counter < 0) (void)fprintf(stderr, "no counter of instructions\n");
    cost_of(test, counter, 0);
    cost_of(test, counter, FRONT_ACTIONS);
    if (counter >= 0) CHECK_EQ_I64(test, close(counter), 0);
}

CTEST_SUITE("club_changed_rows",
            {"every_number_of_changed_rows_settles_in_one_start", t_every_number_of_changed_rows_settles_in_one_start},
            {"actions_added_at_the_end_settle_in_one_start_and_back", t_actions_added_at_the_end_settle_in_one_start_and_back},
            {"a_retired_action_settles_in_one_start_and_back", t_a_retired_action_settles_in_one_start_and_back},
            {"the_cost_of_a_start_with_changed_rows", t_the_cost_of_a_start_with_changed_rows})
