#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/fleetsim/src/fleetsim_internal.h"

enum { STREAM_NET = 0, STREAM_HEAD = 1, STREAM_MACHINES = 2 };

static bool is_up(const fleetsim *fleet, uint16_t host) {
    return host == FLEETSIM_HEAD ? fleet->head.up : fleet->nodes[host].up;
}

uint64_t fleetsim_own_ms(fleetsim *fleet, uint16_t host) {
    const ports_clock_t clock = simclock_port(&fleet->machines[host].clock);
    return clock.ops->now_ms(clock.ctx);
}

static void send_frame(fleetsim *fleet, netsim_path path, uint32_t len, bool *sent) {
    bool ok;
    fleet->sent.path = path;
    fleet->sent.len = len;
    fleetsim_tell(fleet, &(fleetsim_note){.what = FLEETSIM_SENT, .host = path.from, .number = path.into, .bytes = fleet->sent.bytes,
                                          .len = len});
    ok = netsim_send(&fleet->net, &fleet->sent, fleet->world_ms) == NETSIM_OK;
    if (!ok) fleet->refused_sends++;
    if (sent != NULL) *sent = ok;
}

bool fleetsim_send(fleetsim *fleet, netsim_path path, uint32_t len) {
    bool sent = false;
    send_frame(fleet, path, len, &sent);
    return sent;
}

void fleetsim_send_counted(fleetsim *fleet, netsim_path path, uint32_t len) {
    send_frame(fleet, path, len, NULL);
}

void fleetsim_kill(fleetsim *fleet, uint16_t host) {
    if (host >= fleet->setup.hosts || !is_up(fleet, host)) return;
    if (host == FLEETSIM_HEAD) {
        fleetsim_head_drop(&fleet->head);
    } else {
        fleet->nodes[host].up = false;
    }
    fleetsim_tell(fleet, &(fleetsim_note){.what = FLEETSIM_STOPPED, .host = host});
}

void fleetsim_fail(fleetsim *fleet, uint16_t host) {
    if (!fleetsim_is_hit(fleet, host)) fleet->stops++;
    fleetsim_kill(fleet, host);
}

static void open_host(fleetsim *fleet, uint16_t host, bool *opened) {
    bool good;
    fleetsim_tell(fleet, &(fleetsim_note){.what = FLEETSIM_OPENED, .host = host, .number = fleet->machines[host].boot});
    fleetsim_enter(fleet, host);
    good = host == FLEETSIM_HEAD ? fleetsim_head_open(fleet) : fleetsim_node_open(&fleet->nodes[host]);
    if (!good) fleetsim_fail(fleet, host);
    fleetsim_leave(fleet, host);
    if (opened != NULL) *opened = good;
}

bool fleetsim_start(fleetsim *fleet, uint16_t host) {
    bool opened = false;
    if (host >= fleet->setup.hosts || is_up(fleet, host) || !machinesim_runs(&fleet->machines[host])) return false;
    open_host(fleet, host, &opened);
    return opened;
}

void fleetsim_start_or_fail(fleetsim *fleet, uint16_t host) {
    if (host >= fleet->setup.hosts || is_up(fleet, host) || !machinesim_runs(&fleet->machines[host])) return;
    open_host(fleet, host, NULL);
}

static bool make_machine(fleetsim *fleet, uint16_t host, const simrng_t *root) {
    const fleetsim_setup *setup = &fleet->setup;
    const bool is_head = host == FLEETSIM_HEAD;
    simrng_t random;
    machinesim_setup made = {.profile = &setup->profiles[host], .random = &random, .wall_sec = setup->wall_sec};
    made.storage = is_head ? setup->disk.bytes : fleet->nodes[host].disk;
    made.storage_bytes = is_head ? setup->disk.size : FLEETSIM_NODE_DISK;
    made.files = is_head ? FLEETSIM_HEAD_FILES : FLEETSIM_NODE_FILES;
    made.content_bytes = is_head ? setup->disk.size - simfs_storage_bytes(FLEETSIM_HEAD_FILES, 0) : FLEETSIM_NODE_CONTENT;
    simrng_split(root, STREAM_MACHINES + (uint64_t)host, &random);
    return machinesim_init(&fleet->machines[host], &made) && (is_head || fleetsim_node_init(fleet, host));
}

static bool make_net(fleetsim *fleet, const simrng_t *root) {
    const uint32_t hosts = fleet->setup.hosts;
    simrng_t random;
    bool good;
    simrng_split(root, STREAM_NET, &random);
    good = netsim_init(&fleet->net, hosts, &random);
    for (uint16_t host = 1; host < hosts; host++) {
        good = good && netsim_link_set(&fleet->net, (netsim_path){FLEETSIM_HEAD, host}, &fleet->setup.link, 0) &&
               netsim_link_set(&fleet->net, (netsim_path){host, FLEETSIM_HEAD}, &fleet->setup.link, 0);
    }
    return good;
}

bool fleetsim_init(fleetsim *fleet, const fleetsim_setup *setup) {
    simrng_t root;
    bool good;
    memset(fleet, 0, sizeof *fleet);
    fleet->setup = *setup;
    simrng_seed(&root, setup->seed);
    simrng_split(&root, STREAM_HEAD, &fleet->head.random);
    good = make_net(fleet, &root) && fleetsim_faults_init(fleet);
    for (uint16_t host = 0; good && host < setup->hosts; host++) {
        good = make_machine(fleet, host, &root) && fleetsim_start(fleet, host);
    }
    return good;
}

static uint64_t due_of(fleetsim *fleet, uint16_t host) {
    const machinesim *machine = &fleet->machines[host];
    if (!machinesim_runs(&fleet->machines[host])) {
        return machine->stalled_until_ms > fleet->world_ms ? machine->stalled_until_ms : NETSIM_NEVER;
    }
    return host == FLEETSIM_HEAD ? fleetsim_head_due(&fleet->head) : fleetsim_node_due(&fleet->nodes[host]);
}

static uint64_t next_ms(fleetsim *fleet) {
    const uint64_t fault_ms = fleetsim_faults_due(fleet);
    uint64_t next = netsim_next_ms(&fleet->net);
    next = fault_ms < next ? fault_ms : next;
    for (uint16_t host = 0; host < fleet->setup.hosts; host++) {
        const uint64_t due_ms = due_of(fleet, host);
        next = due_ms < next ? due_ms : next;
    }
    return next > fleet->world_ms ? next : fleet->world_ms;
}

static void move_clocks(fleetsim *fleet, uint64_t world_ms) {
    for (uint16_t host = 0; host < fleet->setup.hosts; host++) {
        if (host != FLEETSIM_HEAD) fleetsim_node_pass(&fleet->nodes[host], world_ms - fleet->world_ms);
        machinesim_advance(&fleet->machines[host], world_ms);
    }
    fleet->world_ms = world_ms;
}

static void take_frames(fleetsim *fleet) {
    while (netsim_take(&fleet->net, fleet->world_ms, &fleet->taken)) {
        const netsim_path path = fleet->taken.path;
        const bool here = is_up(fleet, path.into) && machinesim_runs(&fleet->machines[path.into]);
        fleetsim_tell(fleet, &(fleetsim_note){.what = here ? FLEETSIM_TAKEN : FLEETSIM_MISSED, .host = path.into, .number = path.from,
                                              .bytes = fleet->taken.bytes, .len = fleet->taken.len});
        if (!here) continue;
        fleetsim_enter(fleet, path.into);
        if (path.into == FLEETSIM_HEAD) {
            fleetsim_head_take(fleet);
        } else {
            fleetsim_node_take(&fleet->nodes[path.into]);
        }
        fleetsim_leave(fleet, path.into);
    }
}

static void stop_without_disk(fleetsim *fleet) {
    for (uint16_t host = 0; host < fleet->setup.hosts; host++) {
        if (is_up(fleet, host) && !machinesim_is_up(&fleet->machines[host])) fleetsim_fail(fleet, host);
    }
}

static void turn_process(fleetsim *fleet, uint16_t host) {
    if (!machinesim_runs(&fleet->machines[host])) return;
    fleetsim_enter(fleet, host);
    if (host == FLEETSIM_HEAD) {
        fleetsim_head_turn(fleet);
    } else {
        fleetsim_node_turn(&fleet->nodes[host]);
    }
    fleetsim_leave(fleet, host);
}

static void turn(fleetsim *fleet) {
    fleetsim_faults_turn(fleet);
    take_frames(fleet);
    for (uint16_t host = 1; host < fleet->setup.hosts; host++) {
        if (machinesim_runs(&fleet->machines[host])) boxsim_advance(&fleet->nodes[host].boxes, fleet->nodes[host].box_ms);
    }
    fleetsim_strike(fleet);
    for (uint16_t host = 1; host < fleet->setup.hosts; host++) turn_process(fleet, host);
    turn_process(fleet, FLEETSIM_HEAD);
    stop_without_disk(fleet);
}

bool fleetsim_run_to(fleetsim *fleet, uint64_t world_ms) {
    uint64_t next = next_ms(fleet);
    while (next <= world_ms) {
        move_clocks(fleet, next);
        turn(fleet);
        next = next_ms(fleet);
    }
    if (world_ms > fleet->world_ms) move_clocks(fleet, world_ms);
    return fleet->net.counts.no_room == 0;
}
