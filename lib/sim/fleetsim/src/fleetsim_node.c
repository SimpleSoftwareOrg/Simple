#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/mod/nodework/catalog/nodebook_book.h"
#include "lib/sim/fleetsim/src/fleetsim_internal.h"
#include "lib/sim/testfit/testfit.h"

enum { FILE_MODE = 0600, KIBIBYTE = 1024 };

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "the low half of a figure comes first");
_Static_assert(ATTEMPTFILE_STARTED_BYTES <= ATTEMPTFILE_END_BYTES, "one buffer holds both records of a box");
_Static_assert((int)ATTEMPTFILE_CAUSE_EXIT == (int)BOXSIM_EXIT + 1 && (int)ATTEMPTFILE_CAUSE_WALL == (int)BOXSIM_WALL + 1 &&
                   (int)ATTEMPTFILE_CAUSE_STOPPED == (int)BOXSIM_STOPPED + 1 && (int)ATTEMPTFILE_CAUSE_MEMORY == (int)BOXSIM_MEMORY + 1 &&
                   (int)ATTEMPTFILE_CAUSE_DISK == (int)BOXSIM_DISK + 1,
               "the causes of a box come in the order of the file's");

static machinesim *machine_of(const fleetsim_node *node) {
    return &node->fleet->machines[node->host];
}

static attemptfile_key key_of(const fleetsim_node *node, uint64_t box) {
    return (attemptfile_key){.seq = box, .cluster = node->fleet->setup.cluster, .epoch = NODEBOOK_EPOCH};
}

static bool store(fleetsim_node *node, const attemptfile_key *key, attemptfile_kind kind, uint32_t len) {
    const ports_kfs_t disk = simfs_port(&machine_of(node)->disk);
    const fleetsim_writer before = fleetsim_writes(node->fleet, node->host, FLEETSIM_BOX);
    char name[ATTEMPTFILE_NAME_BYTES];
    const bool good = attemptfile_name_write(name, key, kind) &&
                      disk.ops->replace(disk.ctx, core_str_from_cstr(name), (ports_bytes_t){node->fleet->record, len}, FILE_MODE) == PORTS_KFS_OK;
    node->turn_at_ms = node->fleet->world_ms;
    fleetsim_now_writes(node->fleet, node->host, before);
    return good;
}

static bool box_started(void *context, uint64_t box) {
    fleetsim_node *node = context;
    uint8_t *bytes = node->fleet->record;
    const attemptfile_started record = {.key = key_of(node, box), .boot = machine_of(node)->boot};
    if (!attemptfile_started_write(bytes, &record)) return false;
    if (!store(node, &record.key, ATTEMPTFILE_STARTED, ATTEMPTFILE_STARTED_BYTES)) return false;
    fleetsim_tell(node->fleet, &(fleetsim_note){.what = FLEETSIM_BEGAN, .host = node->host, .number = box, .bytes = bytes,
                                                .len = ATTEMPTFILE_STARTED_BYTES});
    return true;
}

static uint32_t cut_to_32(uint64_t figure) {
    const uint64_t most = figure < UINT32_MAX ? figure : UINT32_MAX;
    uint32_t low;
    memcpy(&low, &most, sizeof low);
    return low;
}

static void box_ended(void *context, uint64_t box, const boxsim_end *end) {
    fleetsim_node *node = context;
    uint8_t *bytes = node->fleet->record;
    attemptfile_end record = {.key = key_of(node, box), .cause = (uint32_t)end->cause + ATTEMPTFILE_CAUSE_EXIT, .code = (int32_t)end->code};
    record.cpu_ms = cut_to_32(end->cpu_ms);
    record.peak_kib = cut_to_32(end->memory_bytes / KIBIBYTE);
    memcpy(record.result_digest, &end->digest, sizeof end->digest);
    if (!attemptfile_end_write(bytes, &record)) return;
    fleetsim_tell(node->fleet, &(fleetsim_note){.what = FLEETSIM_ENDED, .host = node->host, .number = box, .bytes = bytes,
                                                .len = ATTEMPTFILE_END_BYTES});
    if (!store(node, &record.key, ATTEMPTFILE_END, ATTEMPTFILE_END_BYTES)) node->fleet->lost_ends++;
}

bool fleetsim_node_box_start(void *context, const attemptfile_spec *spec) {
    fleetsim_node *node = context;
    const fleetsim_caller *caller = &node->fleet->setup.caller;
    const boxsim_limits limits = {spec->demand.memory_bytes, spec->demand.disk_bytes, spec->wall_limit_ms};
    const boxsim_script *script = caller->script(caller->context, spec);
    return script != NULL && boxsim_start(&node->boxes, spec->key.seq, &limits, script) == BOXSIM_OK;
}

void fleetsim_node_box_stop(void *context, const attemptfile_key *key) {
    fleetsim_node *node = context;
    testfit_sure(boxsim_stop(&node->boxes, key->seq));
}

nodekeep_box fleetsim_node_box_state(void *context, const attemptfile_key *key) {
    static const nodekeep_box states[] = {[BOXSIM_GONE] = NODEKEEP_BOX_GONE,
                                          [BOXSIM_STARTING] = NODEKEEP_BOX_STARTING,
                                          [BOXSIM_RUNNING] = NODEKEEP_BOX_ALIVE};
    const fleetsim_node *node = context;
    return states[boxsim_state_of(&node->boxes, key->seq)];
}

uint32_t fleetsim_node_box_list(void *context, attemptfile_key *keys, uint32_t capacity) {
    const fleetsim_node *node = context;
    uint64_t names[BOXSIM_BOXES];
    const uint32_t count = boxsim_list(&node->boxes, names, capacity < BOXSIM_BOXES ? capacity : BOXSIM_BOXES);
    for (uint32_t index = 0; index < count; index++) keys[index] = key_of(node, names[index]);
    return count;
}

bool fleetsim_node_box_forget(void *context, const attemptfile_key *key) {
    return fleetsim_node_box_state(context, key) == NODEKEEP_BOX_GONE;
}

static bool line_send(void *context, const unsigned char *frame, uint32_t len) {
    fleetsim_node *node = context;
    memcpy(node->fleet->sent.bytes, frame, len);
    return fleetsim_send(node->fleet, (netsim_path){node->host, FLEETSIM_HEAD}, len);
}

static const boxsim_hooks_ops node_box_ops = {.started = box_started, .ended = box_ended};

bool fleetsim_node_init(fleetsim *fleet, uint16_t host) {
    fleetsim_node *node = &fleet->nodes[host];
    node->fleet = fleet;
    node->host = host;
    return boxsim_init(&node->boxes, &fleet->machines[host].profile, &(boxsim_hooks){node, &node_box_ops}, 0);
}

static const nodekeep_boxes_ops fleetsim_boxes_ops = {
    fleetsim_node_box_start, fleetsim_node_box_stop, fleetsim_node_box_state, fleetsim_node_box_list,
    fleetsim_node_box_forget};

bool fleetsim_node_open(fleetsim_node *node) {
    const machinesim_profile *profile = &machine_of(node)->profile;
    const nodekeep_setup setup = {.files = simfs_port(&machine_of(node)->disk),
                                  .boxes = {node, &fleetsim_boxes_ops},
                                  .line = {node, line_send},
                                  .size = {profile->memory_bytes, profile->disk_bytes, profile->network_bytes,
                                           cut_to_32(profile->cores_milli), cut_to_32(profile->disk_ops)},
                                  .boot = machine_of(node)->boot, .cluster = node->fleet->setup.cluster,
                                  .epoch = NODEBOOK_EPOCH, .node = node->host};
    node->turn_at_ms = node->fleet->world_ms;
    node->up = true;
    return nodekeep_open(&node->keep, &setup);
}

uint64_t fleetsim_node_due(const fleetsim_node *node) {
    const uint64_t box_ms = boxsim_next_ms(&node->boxes);
    const uint64_t turn_ms = node->up ? node->turn_at_ms : NETSIM_NEVER;
    uint64_t due_ms = NETSIM_NEVER;
    if (box_ms != BOXSIM_NEVER) due_ms = node->fleet->world_ms + (box_ms > node->box_ms ? box_ms - node->box_ms : 0);
    return due_ms < turn_ms ? due_ms : turn_ms;
}

void fleetsim_node_pass(fleetsim_node *node, uint64_t milliseconds) {
    if (machinesim_runs(machine_of(node))) node->box_ms += milliseconds;
    if (node->box_ms > node->boxes.now_ms + 1u) boxsim_advance(&node->boxes, node->box_ms - 1u);
}

void fleetsim_node_take(fleetsim_node *node) {
    const netsim_frame *frame = &node->fleet->taken;
    node->turn_at_ms = node->fleet->world_ms;
    if (!nodekeep_take(&node->keep, frame->bytes, frame->len)) fleetsim_fail(node->fleet, node->host);
}

void fleetsim_node_turn(fleetsim_node *node) {
    if (!node->up || node->turn_at_ms > node->fleet->world_ms) return;
    node->turn_at_ms = node->fleet->world_ms + FLEETSIM_TURN_MS;
    if (!nodekeep_turn(&node->keep, fleetsim_own_ms(node->fleet, node->host))) fleetsim_fail(node->fleet, node->host);
}
