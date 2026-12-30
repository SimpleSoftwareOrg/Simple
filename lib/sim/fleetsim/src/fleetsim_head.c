#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/drv/nodeframe/nodeframe.h"
#include "lib/sim/fleetsim/src/fleetsim_internal.h"

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline_ms) {
    (void)context;
    (void)key;
    (void)deadline_ms;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    (void)context;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    (void)context;
    return true;
}

static const ports_lock_ops_t only_one_head = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static void send_body(fleetsim *fleet, uint16_t host, const nodeframe_body *body) {
    uint32_t len = 0;
    if (nodeframe_write(fleet->sent.bytes, &len, body) == NODEFRAME_OK) {
        (void)fleetsim_send(fleet, (netsim_path){FLEETSIM_HEAD, host}, len);
    }
}

static bool deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    fleetsim *fleet = outlet->context;
    const fleetsim_kinds *kinds = &fleet->setup.kinds;
    nodework_want want;
    fleetsim_tell(fleet, &(fleetsim_note){.what = FLEETSIM_STORED, .number = delivery->head.seq, .kind = delivery->head.kind,
                                          .again = delivery->again, .bytes = delivery->payload, .len = delivery->head.len});
    if (delivery->system == kinds->system && delivery->head.kind == kinds->want) {
        memcpy(&want, delivery->payload, sizeof want);
        send_body(fleet, want.node, &(nodeframe_body){delivery->payload, delivery->head.len, NODEFRAME_WANT});
    }
    return true;
}

bool fleetsim_head_open(fleetsim *fleet) {
    fleetsim_head *head = &fleet->head;
    evhost_config config = fleet->setup.core;
    config.files = simfs_port(&fleet->machines[FLEETSIM_HEAD].disk);
    config.file_name = core_str_from_cstr("events");
    config.lock = (ports_lock_t){&only_one_head, NULL};
    config.lock_key = core_str_from_cstr("events.lock");
    config.wall = simclock_wall_port(&fleet->machines[FLEETSIM_HEAD].clock);
    config.random = simrng_port(&head->random);
    config.outlet = (evhost_outlet){fleet, deliver};
    config.guard = &head->guard;
    head->turn_at_ms = fleet->world_ms;
    head->beat_at_ms = fleet->world_ms;
    head->up = true;
    return evhost_open(&head->core, &config, NULL) == EVHOST_OK &&
           nodehealth_init(&head->health, (1u << fleet->setup.hosts) - 1u - (1u << FLEETSIM_HEAD), evhost_starts(&head->core),
                           fleetsim_own_ms(fleet, FLEETSIM_HEAD));
}

void fleetsim_head_drop(fleetsim_head *head) {
    memset(&head->core, 0, sizeof head->core);
    head->guard.poisoned = false;
    head->up = false;
}

uint64_t fleetsim_head_due(const fleetsim_head *head) {
    if (!head->up) return NETSIM_NEVER;
    return head->turn_at_ms < head->beat_at_ms ? head->turn_at_ms : head->beat_at_ms;
}

static bool settle(fleetsim *fleet) {
    evhost_rc said = EVHOST_OK;
    while (said == EVHOST_OK) said = evhost_run(&fleet->head.core, NULL);
    if (said != EVHOST_IDLE) fleetsim_fail(fleet, FLEETSIM_HEAD);
    return said == EVHOST_IDLE;
}

static bool push(fleetsim *fleet, uint16_t kind, const void *payload, uint32_t len) {
    const evhost_input input = {.system = fleet->setup.kinds.system, .kind = kind, .len = len, .payload = payload};
    evhost_rc said = evhost_push(&fleet->head.core, &input);
    if (said == EVHOST_FULL && !settle(fleet)) return false;
    if (said == EVHOST_FULL) said = evhost_push(&fleet->head.core, &input);
    if (said != EVHOST_OK) fleetsim_fail(fleet, FLEETSIM_HEAD);
    return said == EVHOST_OK;
}

uint64_t fleetsim_ask(fleetsim *fleet, const nodework_job_wanted *wanted) {
    const fleetsim_kinds *kinds = &fleet->setup.kinds;
    uint64_t number = 0;
    if (!fleet->head.up || !machinesim_runs(&fleet->machines[FLEETSIM_HEAD])) return 0;
    fleetsim_enter(fleet, FLEETSIM_HEAD);
    if (settle(fleet)) number = evhost_next_seq(&fleet->head.core, kinds->system);
    if (number != 0 && !(push(fleet, kinds->job_wanted, wanted, sizeof *wanted) && settle(fleet))) number = 0;
    fleetsim_leave(fleet, FLEETSIM_HEAD);
    return number;
}

void fleetsim_head_take(fleetsim *fleet) {
    fleetsim_head *head = &fleet->head;
    const fleetsim_kinds *kinds = &fleet->setup.kinds;
    nodehealth_sign sign = {.node = fleet->taken.path.from};
    nodework_beat beat;
    nodeframe_body body;
    if (nodeframe_read(fleet->taken.bytes, fleet->taken.len, &body) != NODEFRAME_OK) return;
    if (body.entry == NODEFRAME_BEAT) {
        memcpy(&beat, body.bytes, sizeof beat);
        sign.echo_ms = beat.heard_ms;
        sign.echo_starts = beat.heard_starts;
    }
    nodehealth_heard(&head->health, &sign, fleetsim_own_ms(fleet, FLEETSIM_HEAD));
    if (body.entry == NODEFRAME_REPORT || body.entry == NODEFRAME_REFUSED) {
        head->turn_at_ms = fleet->world_ms;
        (void)push(fleet, body.entry == NODEFRAME_REPORT ? kinds->report : kinds->refused, body.bytes, body.len);
    }
}

static void look_at_health(fleetsim *fleet) {
    nodework_node_changed changes[NODEHEALTH_NODES];
    const uint64_t own_ms = fleetsim_own_ms(fleet, FLEETSIM_HEAD);
    const uint32_t count = nodehealth_turn(&fleet->head.health, own_ms, changes, NODEHEALTH_NODES);
    for (uint32_t index = 0; index < count && fleet->head.up; index++) {
        const nodework_node_changed *change = &changes[index];
        fleetsim_tell(fleet, &(fleetsim_note){.what = FLEETSIM_HEALTH, .host = change->node, .number = change->health});
        (void)push(fleet, fleet->setup.kinds.node_changed, change, sizeof *change);
    }
}

static void send_beats(fleetsim *fleet) {
    const nodework_beat beat = {.boot = fleet->machines[FLEETSIM_HEAD].boot,
                                .starts = evhost_starts(&fleet->head.core),
                                .own_ms = fleetsim_own_ms(fleet, FLEETSIM_HEAD),
                                .node = FLEETSIM_HEAD};
    fleet->head.beat_at_ms = fleet->world_ms + FLEETSIM_BEAT_MS;
    for (uint16_t host = 1; host < fleet->setup.hosts; host++) {
        send_body(fleet, host, &(nodeframe_body){(const unsigned char *)&beat, sizeof beat, NODEFRAME_BEAT});
    }
}

void fleetsim_head_turn(fleetsim *fleet) {
    fleetsim_head *head = &fleet->head;
    if (fleetsim_head_due(head) > fleet->world_ms) return;
    head->turn_at_ms = fleet->world_ms + FLEETSIM_TURN_MS;
    fleetsim_tell(fleet, &(fleetsim_note){.what = FLEETSIM_TURNED});
    look_at_health(fleet);
    if (head->up && settle(fleet) && head->beat_at_ms <= fleet->world_ms) send_beats(fleet);
}
