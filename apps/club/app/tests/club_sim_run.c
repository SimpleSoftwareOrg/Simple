#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"

enum { STATES = 512, SELECTORS = 128, SNAPSHOT_BYTES = 134217728, FLIP = 1 };

typedef struct sim_states {
    uint32_t sizes[STATES];
    uint32_t count;
    uint64_t used;
    bool broken;
} sim_states;

typedef void (*sim_state_fn)(sim_states *states, const unsigned char *bytes, uint32_t size);

static const char FILE_NAME[] = "events.raw";

hostsim club_sim_host;
walk_kit_file club_sim_clean;
walk_kit_file club_sim_walked;
static unsigned char snapshot[SNAPSHOT_BYTES];
static sim_states live_states;
static sim_states replay_states;
static const char *visiting;
static const char *differing;

bool club_sim_fresh(const root_config *config) {
    hostsim_config given = {.root = config};
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given) || hostsim_serve_keys(&club_sim_host) != 1) return false;
    return club_sim_again();
}

bool club_sim_again(void) {
    return hostsim_start(&club_sim_host) == HOSTSIM_RUNNING && hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

bool club_sim_stopped(void) {
    return hostsim_stop(&club_sim_host) == ROOT_EXIT_OK;
}

bool club_sim_die_at(uint64_t point) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = point};
    return club_disk_fault(&fault);
}

bool club_sim_walk(walk_kit_file *file) {
    rawfile_rc result;
    walk_kit_clear(file);
    result = hostsim_records(&club_sim_host, walk_kit_keep, file);
    if (result == RAWFILE_MISSING) return true;
    return result == RAWFILE_OK && !file->overflow;
}

bool club_sim_walk_left(walk_kit_file *file) {
    if (hostsim_running(&club_sim_host) && !club_sim_stopped()) return false;
    (void)club_disk_revive();
    return club_sim_walk(file);
}

uint64_t club_sim_points(void) {
    return club_disk_steps();
}

uint64_t club_sim_syncs(void) {
    return club_disk_fsyncs();
}

static void keep_state(sim_states *states, const unsigned char *bytes, uint32_t size) {
    if (states->count >= STATES || size > SNAPSHOT_BYTES - states->used) {
        states->broken = true;
        return;
    }
    memcpy(snapshot + states->used, bytes, size);
    states->sizes[states->count] = size;
    states->used += size;
    states->count++;
}

static void match_state(sim_states *states, const unsigned char *bytes, uint32_t size) {
    uint32_t index = states->count;
    if (index >= live_states.count || live_states.sizes[index] != size) {
        states->broken = true;
        differing = visiting;
        return;
    }
    if (memcmp(snapshot + states->used, bytes, size) != 0) {
        states->broken = true;
        differing = visiting;
    }
    states->sizes[index] = size;
    states->used += size;
    states->count++;
}

static void visit_states(sim_states *states, bool replayed) {
    uint16_t systems = club_sim_host.config.root->host->application->system_count;
    sim_state_fn visit = replayed ? match_state : keep_state;
    memset(states, 0, sizeof *states);
    for (uint16_t system = 0; system < systems; system++) {
        visiting = club_sim_host.config.root->host->application->systems[system]->name;
        for (uint16_t selector = 0; selector < SELECTORS; selector++) {
            uint32_t size = 0;
            const void *bytes = replayed ? evreplay_state(&club_sim_host.replay, system, selector, &size)
                                         : evhost_state(&club_sim_host.memory.host, system, selector, &size);
            if (bytes == NULL) break;
            visit(states, bytes, size);
        }
    }
}

static bool states_equal(void) {
    if (live_states.broken || replay_states.broken || live_states.count == 0) return false;
    return replay_states.count == live_states.count;
}

static evreplay_rc fold(evreplay_report *report) {
    const evhost_config *hosting = club_sim_host.config.root->host;
    evreplay_config config = {.application = hosting->application,
                              .files = club_sim_host.config.data,
                              .file_name = {FILE_NAME, sizeof FILE_NAME - 1u},
                              .guard = &club_sim_host.guard,
                              .tables = hosting->tables,
                              .memory = hosting->memory.bytes,
                              .memory_bytes = hosting->memory.size,
                              .scratch = hosting->scratch,
                              .scratch_bytes = hosting->scratch_bytes,
                              .group_bytes = hosting->group_bytes,
                              .window_bytes = hosting->window_bytes,
                              .fold_only = true};
    club_sim_host.guard.poisoned = false;
    return evreplay_run(&club_sim_host.replay, &config, report);
}

const char *club_sim_fold_differs(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    differing = "";
    visit_states(&live_states, false);
    if (!club_sim_stopped()) return "the club does not stop";
    if (fold(&report) != EVREPLAY_SAME) return "the log does not replay";
    visit_states(&replay_states, true);
    if (states_equal()) return "";
    return differing[0] != '\0' ? differing : "the number of states";
}

bool club_sim_recovered(void) {
    return club_sim_again() && club_sim_fold_differs()[0] == '\0';
}

uint64_t club_sim_state_bytes(void) {
    return live_states.broken ? 0 : live_states.used;
}

bool club_sim_flip_caught(uint64_t place) {
    bool caught;
    if (place >= club_sim_state_bytes()) return false;
    snapshot[place] ^= FLIP;
    visit_states(&replay_states, true);
    caught = !states_equal();
    snapshot[place] ^= FLIP;
    visit_states(&replay_states, true);
    return caught && states_equal();
}

bool club_sim_replays_same(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_replay(&club_sim_host, &report) == EVREPLAY_SAME;
}
