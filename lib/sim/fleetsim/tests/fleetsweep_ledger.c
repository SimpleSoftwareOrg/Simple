#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/mod/nodework/catalog/nodebook_book.h"
#include "lib/sim/fleetsim/tests/fleetkit_app.h"
#include "lib/sim/fleetsim/tests/fleetsweep_ledger.h"

enum { GRACE_MS = 120000, WAIT_MOST_MS = 90000 };

void fleetsweep_break(fleetsweep_world *world, fleetsweep_check check, uint64_t number) {
    fleetsweep_result *result = world->result;
    if (!fleetsweep_found(result, check)) result->finds[check] = (fleetsweep_find){world->fleet.world_ms, number};
    result->broken |= 1u << check;
}

const fleetsweep_job *fleetsweep_job_of(const fleetsweep_world *world, uint32_t ask) {
    return &world->plan->jobs[world->asks[ask].job];
}

fleetsweep_try *fleetsweep_try_of(fleetsweep_world *world, uint64_t seq) {
    uint32_t index = 0;
    while (index < world->try_count && world->tries[index].seq != seq) index++;
    if (index == FLEETSWEEP_TRIES) {
        fleetsweep_break(world, FLEETSWEEP_RUNS, seq);
        index--;
    }
    if (index == world->try_count) world->try_count++;
    world->tries[index].seq = seq;
    return &world->tries[index];
}

bool fleetsweep_is_result(const attemptfile_end *end) {
    return end->cause == ATTEMPTFILE_CAUSE_EXIT || end->cause == ATTEMPTFILE_CAUSE_WALL ||
           end->cause == ATTEMPTFILE_CAUSE_MEMORY || end->cause == ATTEMPTFILE_CAUSE_DISK;
}

static bool lives_elsewhere(const fleetsweep_world *world, const fleetsweep_try *row) {
    for (uint32_t index = 0; index < world->try_count; index++) {
        const fleetsweep_try *other = &world->tries[index];
        if (other != row && other->lives && other->ask == row->ask) return true;
    }
    return false;
}

static void on_begun(fleetsweep_world *world, const fleetsim_note *note) {
    fleetsweep_try *row = fleetsweep_try_of(world, note->number);
    const bool exclusive = fleetsweep_job_of(world, row->ask)->work_class == NODEWORK_EXCLUSIVE;
    if (row->begun || row->denied) fleetsweep_break(world, FLEETSWEEP_ONE_START, row->seq);
    if (exclusive && (row->lives || lives_elsewhere(world, row))) fleetsweep_break(world, FLEETSWEEP_ONE_LIFE, row->seq);
    row->begun = true;
    row->lives = true;
    world->result->begun++;
}

static bool read_end(const char *bytes, size_t len, attemptfile_end *end) {
    return attemptfile_end_read((core_str_t){bytes, len}, end);
}

static void on_ended(fleetsweep_world *world, const fleetsim_note *note) {
    fleetsweep_try *row = fleetsweep_try_of(world, note->number);
    char bytes[ATTEMPTFILE_END_BYTES] = {0};
    memcpy(bytes, note->bytes, note->len < sizeof bytes ? note->len : sizeof bytes);
    if (!read_end(bytes, sizeof bytes, &row->end)) fleetsweep_break(world, FLEETSWEEP_RUNS, row->seq);
    row->lives = false;
    row->unsure = true;
    world->some_unsure = true;
}

static void on_fault(fleetsweep_world *world, const fleetsim_note *note) {
    world->result->faulted[note->number]++;
    if (note->number != FLEETSIM_MACHINE_CRASH) return;
    for (uint32_t index = 0; index < world->try_count; index++) {
        fleetsweep_try *row = &world->tries[index];
        if (row->host != note->host) continue;
        row->lives = false;
        row->died = row->died || row->unsure;
    }
}

static bool has_room(const fleetsweep_world *world, uint16_t host, const nodework_demand *more) {
    const machinesim_profile *size = &world->plan->profiles[host];
    nodework_demand sum = *more;
    for (uint32_t index = 0; index < world->try_count; index++) {
        const fleetsweep_try *row = &world->tries[index];
        const nodework_demand *demand = &fleetsweep_job_of(world, row->ask)->demand;
        if (!row->held || row->host != host) continue;
        sum.memory_bytes += demand->memory_bytes;
        sum.disk_bytes += demand->disk_bytes;
        sum.network_bytes += demand->network_bytes;
        sum.cpu_milli += demand->cpu_milli;
        sum.disk_operations += demand->disk_operations;
    }
    return sum.memory_bytes <= size->memory_bytes && sum.disk_bytes <= size->disk_bytes && sum.network_bytes <= size->network_bytes &&
           sum.cpu_milli <= size->cores_milli && sum.disk_operations <= size->disk_ops;
}

static void on_order(fleetsweep_world *world, const nodework_want *want) {
    fleetsweep_try *row;
    if (want->verb != NODEWORK_RUN) return;
    row = fleetsweep_try_of(world, want->key.seq);
    if (row->placed) return;
    row->ask = want->spec_digest[0] < world->ask_count ? want->spec_digest[0] : 0;
    row->host = want->node;
    row->placed = true;
    if (!has_room(world, row->host, &fleetsweep_job_of(world, row->ask)->demand)) fleetsweep_break(world, FLEETSWEEP_ROOM, row->seq);
    row->held = true;
    world->asks[row->ask].known = true;
}

static void on_denied(fleetsweep_world *world, const nodework_not_started *denied) {
    fleetsweep_try *row = fleetsweep_try_of(world, denied->key.seq);
    if (row->begun) fleetsweep_break(world, FLEETSWEEP_ONE_START, row->seq);
    row->denied = true;
    row->held = false;
}

static void on_closed(fleetsweep_world *world, const nodework_ended *ended) {
    fleetsweep_try *row = fleetsweep_try_of(world, ended->key.seq);
    row->held = false;
    if (ended->is_result != 0) world->asks[row->ask].done = true;
}

static void on_dropped(fleetsweep_world *world, const nodework_job_dropped *dropped) {
    for (uint32_t index = 0; index < world->ask_count; index++) {
        if (world->asks[index].number == dropped->job) world->asks[index].done = true;
    }
}

static void take_stored(fleetsweep_world *world, const fleetsim_note *note) {
    nodework_want want;
    nodework_ended ended;
    nodework_not_started denied;
    nodework_job_dropped dropped;
    if (note->kind == FLEETKIT_WANT) {
        memcpy(&want, note->bytes, sizeof want);
        on_order(world, &want);
    } else if (note->kind == FLEETKIT_ENDED) {
        memcpy(&ended, note->bytes, sizeof ended);
        on_closed(world, &ended);
    } else if (note->kind == FLEETKIT_NOT_STARTED) {
        memcpy(&denied, note->bytes, sizeof denied);
        on_denied(world, &denied);
    } else if (note->kind == FLEETKIT_JOB_DROPPED) {
        memcpy(&dropped, note->bytes, sizeof dropped);
        on_dropped(world, &dropped);
    }
}

static void on_stored(fleetsweep_world *world, const fleetsim_note *note) {
    if (note->number <= world->last_stored) return;
    world->last_stored = note->number;
    take_stored(world, note);
}

static bool is_reachable(fleetsweep_world *world, uint16_t host) {
    return world->fleet.nodes[host].up && machinesim_runs(&world->fleet.machines[host]);
}

static bool is_on_a_machine(const fleetsweep_world *world, uint32_t ask, bool *held) {
    for (uint32_t index = 0; index < world->try_count; index++) {
        const fleetsweep_try *row = &world->tries[index];
        if (!row->held || row->ask != ask) continue;
        *held = true;
        if (boxsim_state_of(&world->fleet.nodes[row->host].boxes, row->seq) != BOXSIM_GONE) return true;
    }
    return false;
}

static bool waits(fleetsweep_world *world, uint32_t ask) {
    bool fits = false;
    if (is_on_a_machine(world, ask, &fits)) return false;
    for (uint16_t host = 1; host < world->plan->hosts && !fits; host++) {
        fits = is_reachable(world, host) && has_room(world, host, &fleetsweep_job_of(world, ask)->demand);
    }
    return fits;
}

static void note_wait(fleetsweep_world *world, uint32_t ask, uint64_t wait_ms) {
    if (wait_ms > world->result->longest_wait_ms) world->result->longest_wait_ms = wait_ms;
    if (wait_ms > WAIT_MOST_MS) fleetsweep_break(world, FLEETSWEEP_NO_WAIT, ask);
}

static void on_turn(fleetsweep_world *world) {
    const uint64_t now_ms = world->fleet.world_ms;
    if (now_ms < world->quiet_ms + GRACE_MS) return;
    for (uint32_t index = 0; index < world->ask_count; index++) {
        fleetsweep_ask *ask = &world->asks[index];
        if (!ask->known || ask->done) continue;
        if (!waits(world, index)) {
            ask->waits_from_ms = 0;
        } else if (ask->waits_from_ms == 0) {
            ask->waits_from_ms = now_ms;
        } else {
            note_wait(world, index, now_ms - ask->waits_from_ms);
        }
    }
}

ports_kfs_err_t fleetsweep_end_file(fleetsweep_world *world, const fleetsweep_try *row) {
    const ports_kfs_t disk = simfs_port(&world->fleet.machines[row->host].disk);
    const attemptfile_key key = {.seq = row->seq, .cluster = FLEETSWEEP_CLUSTER, .epoch = NODEBOOK_EPOCH};
    char name[ATTEMPTFILE_NAME_BYTES];
    uint8_t bytes[ATTEMPTFILE_END_BYTES];
    uint8_t own[ATTEMPTFILE_END_BYTES];
    size_t len = 0;
    ports_kfs_err_t said;
    if (!attemptfile_name_write(name, &key, ATTEMPTFILE_END) || !attemptfile_end_write(own, &row->end)) return PORTS_KFS_E_NAME;
    said = disk.ops->read_all(disk.ctx, core_str_from_cstr(name), (ports_room_t){bytes, sizeof bytes}, &len);
    if (said != PORTS_KFS_OK) return said;
    return len == sizeof own && memcmp(bytes, own, sizeof own) == 0 ? PORTS_KFS_OK : PORTS_KFS_E_NOT_FOUND;
}

static void look_for_end(fleetsweep_world *world, fleetsweep_try *row) {
    const ports_kfs_err_t said = fleetsweep_end_file(world, row);
    row->kept = said == PORTS_KFS_OK;
    row->unsure = said != PORTS_KFS_OK && said != PORTS_KFS_E_NOT_FOUND;
    if (said == PORTS_KFS_E_NOT_FOUND && !row->died) fleetsweep_break(world, FLEETSWEEP_KEPT_END, row->seq);
}

void fleetsweep_ledger_settle(fleetsweep_world *world) {
    if (!world->some_unsure) return;
    world->some_unsure = false;
    for (uint32_t index = 0; index < world->try_count; index++) {
        if (world->tries[index].unsure) look_for_end(world, &world->tries[index]);
        world->some_unsure = world->some_unsure || world->tries[index].unsure;
    }
}

void fleetsweep_ledger_note(fleetsweep_world *world, const fleetsim_note *note) {
    if (note->what == FLEETSIM_BEGAN) on_begun(world, note);
    if (note->what == FLEETSIM_ENDED) on_ended(world, note);
    if (note->what == FLEETSIM_FAULTED) on_fault(world, note);
    if (note->what == FLEETSIM_STORED) on_stored(world, note);
    if (note->what == FLEETSIM_TURNED) on_turn(world);
}
