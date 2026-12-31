#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/drv/nodeframe/nodeframe.h"
#include "lib/mod/nodework/nodeplace/nodeplace.h"
#include "lib/sim/fleetsim/tests/fleetsweep_ledger.h"
#include "lib/sim/testfit/testfit.h"

enum { SLOT_LOOK = EV_SCOPE_SLOT * EV_SCOPE_KINDS, SLOT_PLACED = SLOT_LOOK + 1, FILE_MODE = 0600, SYNC_LATE_MS = 2000,
       LOST_EVERY = 4 };

#define LARGE_BYTES 20000000000ull

static nodeplace_answer refuse_large(const nodeplace_question *question) {
    if (question->demand.memory_bytes > LARGE_BYTES) return (nodeplace_answer){.reason = NODEPLACE_NO_ROOM};
    return nodeplace_first_fit(question);
}

static nodeplace_request request_of(const ev_view *view, const ev_head *head) {
    static nodeplace_node nodes[NODEBOOK_NODES];
    return (nodeplace_request){.book = ev_view_state(view, 0, sizeof(nodebook_state)), .nodes = nodes, .rule = nodeplace_first_fit,
                               .arrivals = ev_view_state(view, 2, sizeof(nodeplace_arrivals)), .now_us = head->time_us};
}

static void place(const nodeplace_request *request, ev_out *out) {
    static nodeplace_answer answers[NODEPLACE_MOST];
    const uint32_t count = nodeplace_choose(request, answers);
    for (uint32_t index = 0; index < count; index++) {
        const nodework_placed placed = {.job = answers[index].job, .cluster = FLEETSWEEP_CLUSTER, .epoch = NODEBOOK_EPOCH,
                                        .node = answers[index].node};
        unsigned char *room = ev_reserve(out, SLOT_PLACED, sizeof placed);
        if (room == NULL) return;
        memcpy(room, &placed, sizeof placed);
        ev_commit(out);
    }
}

static void look_without_large(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    nodeplace_request request = request_of(view, head);
    (void)payload;
    request.rule = refuse_large;
    place(&request, out);
}

static void look_twice_the_memory(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    static nodebook_state seen;
    nodeplace_request request = request_of(view, head);
    (void)payload;
    memcpy(&seen, request.book, sizeof seen);
    for (uint32_t node = 0; node < NODEBOOK_NODES; node++) seen.nodes[node].size.memory_bytes *= 2u;
    request.book = &seen;
    place(&request, out);
}

const ev_module *fleetsweep_placement(fleetsweep_plant plant) {
    static const ev_emit emits[] = {{.kind = SLOT_PLACED, .most = NODEPLACE_MOST, .entry = &nodework_placed_entry}};
    static ev_handler handler;
    static ev_module planted;
    if (plant != FLEETSWEEP_NO_LARGE && plant != FLEETSWEEP_DOUBLE_MEMORY) return &nodeplace_module;
    handler = (ev_handler){.kind = SLOT_LOOK, .least = sizeof(nodework_look), .entry = &nodework_look_entry, .emits = emits, .emit_count = 1};
    handler.handle = plant == FLEETSWEEP_NO_LARGE ? look_without_large : look_twice_the_memory;
    planted = nodeplace_module;
    planted.handlers = &handler;
    return &planted;
}

static bool name_started(char *name, uint64_t seq) {
    const attemptfile_key key = {.seq = seq, .cluster = FLEETSWEEP_CLUSTER, .epoch = NODEBOOK_EPOCH};
    return attemptfile_name_write(name, &key, ATTEMPTFILE_STARTED);
}

static void hold_started_back(fleetsweep_world *world, const fleetsim_note *note) {
    fleetsweep_try *row = fleetsweep_try_of(world, note->number);
    char name[ATTEMPTFILE_NAME_BYTES];
    if (!name_started(name, note->number)) return;
    row->owed_at_ms = note->world_ms + SYNC_LATE_MS;
    testfit_sure(simfs_remove(&world->fleet.machines[note->host].disk, core_str_from_cstr(name)) == PORTS_KFS_OK);
}

static void sync_started(fleetsweep_world *world, fleetsweep_try *row) {
    machinesim *machine = &world->fleet.machines[row->host];
    const ports_kfs_t disk = simfs_port(&machine->disk);
    const attemptfile_started record = {.key = {.seq = row->seq, .cluster = FLEETSWEEP_CLUSTER, .epoch = NODEBOOK_EPOCH},
                                        .boot = machine->boot};
    uint8_t bytes[ATTEMPTFILE_STARTED_BYTES];
    char name[ATTEMPTFILE_NAME_BYTES];
    row->owed_at_ms = 0;
    if (!row->lives || !name_started(name, row->seq) || !attemptfile_started_write(bytes, &record)) return;
    (void)disk.ops->replace(disk.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, sizeof bytes}, FILE_MODE);
}

static void start_early(fleetsweep_world *world, const fleetsim_note *note) {
    for (uint32_t index = 0; index < world->try_count; index++) {
        fleetsweep_try *row = &world->tries[index];
        const bool ends = note->what == FLEETSIM_ENDED && note->number == row->seq;
        if (row->owed_at_ms != 0 && (ends || row->owed_at_ms <= note->world_ms)) sync_started(world, row);
    }
    if (note->what == FLEETSIM_BEGAN) hold_started_back(world, note);
}

static void forge_forget(fleetsweep_world *world, const fleetsim_note *note) {
    static netsim_frame forged;
    const nodework_want want = {.key = {.seq = note->number, .cluster = FLEETSWEEP_CLUSTER, .epoch = NODEBOOK_EPOCH}, .node = note->host,
                                .verb = NODEWORK_FORGET};
    const nodeframe_body body = {(const unsigned char *)&want, sizeof want, NODEFRAME_WANT};
    forged.path = (netsim_path){FLEETSIM_HEAD, note->host};
    testfit_sure(nodeframe_write(forged.bytes, &forged.len, &body) == NODEFRAME_OK);
    testfit_sure(netsim_send(&world->fleet.net, &forged, note->world_ms) == NETSIM_OK);
}

static void lose_end(fleetsweep_world *world, const fleetsim_note *note) {
    if (note->number % LOST_EVERY != 0) return;
    testfit_sure(simfs_fault(&world->fleet.machines[note->host].disk, &(simfs_fault_t){SIMFS_FAULT_FSYNC_IO, 1}));
}

static bool keep_group(void *context, const rawfile_record *record) {
    uint64_t *group = context;
    *group = record->group;
    return true;
}

static void cut_log(fleetsweep_world *world, const fleetsim_note *note) {
    uint64_t group = 0;
    const bool cut_already = note->what == FLEETSIM_OPENED && world->log_is_cut;
    world->log_is_cut = false;
    if (cut_already || !fleetsweep_log_walk(world, keep_group, &group) || group <= RAWFILE_HEADER_BYTES) return;
    world->log_is_cut = simfs_truncate(&world->fleet.machines[FLEETSIM_HEAD].disk, core_str_from_cstr("events"), group) == PORTS_KFS_OK;
}

static nodekeep_box gone_until_alive(void *context, const attemptfile_key *key) {
    const fleetsim_node *node = context;
    return boxsim_state_of(&node->boxes, key->seq) == BOXSIM_RUNNING ? NODEKEEP_BOX_ALIVE : NODEKEEP_BOX_GONE;
}

static const nodekeep_boxes_ops early_gone_boxes_ops = {
    fleetsim_node_box_start, fleetsim_node_box_stop, gone_until_alive, fleetsim_node_box_list,
    fleetsim_node_box_forget};

static void lose_closed(fleetsweep_world *world, uint16_t host) {
    const ports_kfs_err_t said = simfs_remove(&world->fleet.machines[host].disk, core_str_from_cstr("closed"));
    testfit_sure(said == PORTS_KFS_OK || said == PORTS_KFS_E_NOT_FOUND);
}

static void plant_on_node(fleetsweep_world *world, const fleetsim_note *note) {
    fleetsim_node *node = &world->fleet.nodes[note->host];
    if (world->plant == FLEETSWEEP_CLOSED_LOST && note->what == FLEETSIM_OPENED) {
        lose_closed(world, note->host);
    }
    if (world->plant == FLEETSWEEP_FORGED_FORGET && note->what == FLEETSIM_ENDED) forge_forget(world, note);
    if (world->plant == FLEETSWEEP_END_LOST && note->what == FLEETSIM_ENDED) lose_end(world, note);
    if (world->plant == FLEETSWEEP_EARLY_GONE && note->what == FLEETSIM_TAKEN) node->keep.setup.boxes.ops = &early_gone_boxes_ops;
}

void fleetsweep_plant_note(fleetsweep_world *world, const fleetsim_note *note) {
    const bool opens_or_stops = note->what == FLEETSIM_OPENED || note->what == FLEETSIM_STOPPED;
    if (world->plant == FLEETSWEEP_EARLY_START) start_early(world, note);
    if (note->host != FLEETSIM_HEAD) {
        plant_on_node(world, note);
    } else if (world->plant == FLEETSWEEP_LOG_CUT && opens_or_stops) {
        cut_log(world, note);
    }
}
