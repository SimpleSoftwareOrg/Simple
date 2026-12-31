#include <string.h>

#include "lib/drv/tailcopy/src/tailcopy_internal.h"

enum { TAILCOPY_MS_SEC = 1000 };

static uint32_t tailcopy_count_bits(uint32_t mask) {
    uint32_t count = 0;
    while (mask != 0u) {
        count += mask & 1u;
        mask >>= 1;
    }
    return count;
}

static bool tailcopy_peers_ok(uint32_t peers) { return (peers & 1u) == 0u && tailcopy_count_bits(peers) <= TAILCOPY_MACHINES; }

static bool tailcopy_callbacks_ok(const tailcopy_config *config) {
    return config != NULL && config->sys != NULL && config->send != NULL && config->tell != NULL;
}

static tailcopy_rc tailcopy_check_config(const tailcopy_config *config) {
    if (!tailcopy_callbacks_ok(config) || config->machine == 0u || config->machine > LISTFRAME_MACHINES) return TAILCOPY_ARGUMENT;
    if (config->set_count == 0u || config->set_count > TAILCOPY_SETS || config->sets == NULL) return TAILCOPY_ARGUMENT;
    return tailcopy_peers_ok(config->machines & ~tailcopy_bit(config->machine)) ? TAILCOPY_OK : TAILCOPY_ARGUMENT;
}

static tailcopy_rc tailcopy_load_sets(tailcopy *copy, const tailcopy_config *config) {
    const tailcopy_sys *sys = config->sys;
    for (uint32_t idx = 0; idx < config->set_count; idx++) {
        core_str_t name = config->sets[idx].name;
        int64_t one;
        int64_t two;
        if (!tailcopy_set_valid(name)) return TAILCOPY_ARGUMENT;
        for (uint32_t old = 0; old < idx; old++) {
            if (core_str_eq(copy->sets[old].name, name)) return TAILCOPY_ARGUMENT;
        }
        one = sys->inside(config->sys_context, config->copies, config->sets[idx].folder);
        two = sys->inside(config->sys_context, config->sets[idx].folder, config->copies);
        if (one < 0 || two < 0) return TAILCOPY_DISK;
        if (one == 1 || two == 1) return TAILCOPY_FOLDER_INSIDE;
        memcpy(copy->set_names[idx], name.ptr, name.len);
        copy->sets[idx] = (tailcopy_set){.name = {copy->set_names[idx], name.len}, .folder = config->sets[idx].folder};
    }
    return TAILCOPY_OK;
}

tailcopy_rc tailcopy_init(tailcopy *copy, const tailcopy_config *config, uint64_t now_ms) {
    tailcopy_rc res = copy == NULL ? TAILCOPY_ARGUMENT : tailcopy_check_config(config);
    if (res != TAILCOPY_OK) return res;
    memset(copy, 0, sizeof *copy);
    copy->config = *config;
    copy->config.machines &= ~tailcopy_bit(config->machine);
    copy->config.sets = copy->sets;
    res = tailcopy_load_sets(copy, config);
    if (res != TAILCOPY_OK) return res;
    res = tailcopy_book_load(copy, now_ms);
    if (res != TAILCOPY_OK) return res;
    copy->connected = tailcopy_bit(config->machine);
    copy->greeted[config->machine] = TAILCOPY_DROPS;
    copy->turn_ms = now_ms;
    copy->allowance = TAILCOPY_BURST;
    return TAILCOPY_OK;
}

static tailcopy_where tailcopy_folder_where(const tailcopy *copy) {
    tailcopy_mark dst = {0};
    tailcopy_spot dst_spot = {.path = {NULL, 0}, .folder = copy->config.copies};
    tailcopy_where worst = TAILCOPY_OTHER_DISK;
    if (copy->config.one_disk || copy->config.sys->see(copy->config.sys_context, &dst_spot, &dst) < 0) return TAILCOPY_FOLDER;
    for (uint32_t idx = 0; idx < copy->config.set_count; idx++) {
        tailcopy_mark src = {0};
        tailcopy_spot src_spot = {.path = {NULL, 0}, .folder = copy->sets[idx].folder};
        if (copy->config.sys->see(copy->config.sys_context, &src_spot, &src) < 0 || src.device == dst.device) worst = TAILCOPY_FOLDER;
    }
    return worst;
}

void tailcopy_update_where(tailcopy *copy) {
    if (copy->into == 0u) copy->where = TAILCOPY_NOWHERE;
    else copy->where = copy->into != copy->config.machine ? TAILCOPY_MACHINE : tailcopy_folder_where(copy);
}

tailcopy_where tailcopy_place(const tailcopy *copy) { return copy == NULL ? TAILCOPY_NOWHERE : copy->where; }

tailcopy_rc tailcopy_into(tailcopy *copy, uint32_t machine) {
    uint32_t valid;
    if (copy == NULL) return TAILCOPY_ARGUMENT;
    valid = copy->config.machines | tailcopy_bit(copy->config.machine);
    if (machine != 0u && (valid & tailcopy_bit(machine)) == 0u) return TAILCOPY_ARGUMENT;
    copy->into = machine;
    tailcopy_update_where(copy);
    tailcopy_all_to_asks(copy, true);
    return TAILCOPY_OK;
}

void tailcopy_connected(tailcopy *copy, uint32_t machine) {
    if (copy == NULL || machine == 0u || machine > LISTFRAME_MACHINES) return;
    copy->connected |= tailcopy_bit(machine);
    if (machine != copy->config.machine) copy->greeted[machine] = 0u;
    if (machine == copy->into) tailcopy_all_to_asks(copy, false);
}

void tailcopy_lost(tailcopy *copy, uint32_t machine) {
    if (copy == NULL || machine == 0u || machine > LISTFRAME_MACHINES || machine == copy->config.machine) return;
    copy->connected &= ~tailcopy_bit(machine);
    copy->greeted[machine] = 0u;
}

void tailcopy_machines(tailcopy *copy, uint32_t machines) {
    uint32_t peers;
    if (copy == NULL) return;
    peers = machines & ~tailcopy_bit(copy->config.machine);
    if (tailcopy_peers_ok(peers)) copy->config.machines = peers;
}

void tailcopy_tell(const tailcopy *copy, tailcopy_says what, core_str_t name, uint32_t machine) {
    copy->config.tell(copy->config.context, what, name, machine);
}

bool tailcopy_can_send(const tailcopy *copy, uint32_t machine) {
    if (machine == 0u || (copy->connected & tailcopy_bit(machine)) == 0u) return false;
    return machine == copy->config.machine || copy->greeted[machine] == TAILCOPY_DROPS;
}

static bool tailcopy_ring_push(tailcopy *copy, const unsigned char *bytes, uint32_t length) {
    uint32_t slot;
    if (copy->ring.count >= TAILCOPY_RING) return false;
    slot = (copy->ring.first + copy->ring.count) % TAILCOPY_RING;
    memcpy(copy->ring.bytes[slot], bytes, length);
    copy->ring.length[slot] = length;
    copy->ring.count++;
    return true;
}

bool tailcopy_out(tailcopy *copy, uint32_t machine, const listframe *frame) {
    uint32_t length = 0;
    bool sent;
    if (machine == 0u || (copy->connected & tailcopy_bit(machine)) == 0u) return false;
    if (machine != copy->config.machine && copy->in_turn && copy->frames == 0u) return false;
    if (listframe_write(copy->frame, &length, frame) != LISTFRAME_OK) return false;
    if (machine == copy->config.machine) return tailcopy_ring_push(copy, copy->frame, length);
    sent = copy->config.send(copy->config.context, machine, copy->frame, length);
    if (sent && copy->in_turn) {
        copy->frames--;
        copy->sent_turn++;
    }
    return sent;
}

static void tailcopy_say_out(tailcopy *copy, uint32_t machine) {
    if (!tailcopy_out(copy, machine, &copy->parsed) && copy->unsent < UINT64_MAX) copy->unsent++;
}

void tailcopy_say_at(tailcopy *copy, uint32_t machine, core_str_t name, const listframe_tail_at *body) {
    memset(&copy->parsed, 0, sizeof copy->parsed);
    copy->parsed.kind = LISTFRAME_TAIL_AT;
    copy->parsed.name = name;
    copy->parsed.body.tail_at = *body;
    tailcopy_say_out(copy, machine);
}

void tailcopy_say_drop(tailcopy *copy, uint32_t machine, core_str_t name, listframe_drop_step step) {
    memset(&copy->parsed, 0, sizeof copy->parsed);
    copy->parsed.kind = LISTFRAME_TAIL_DROP;
    copy->parsed.name = name;
    copy->parsed.body.tail_drop.generation = 1u;
    copy->parsed.body.tail_drop.step = step & UINT16_MAX;
    tailcopy_say_out(copy, machine);
}

void tailcopy_frame(tailcopy *copy, uint32_t machine, const listframe *frame, uint64_t now_ms) {
    if (copy == NULL || frame == NULL || machine == 0u || machine > LISTFRAME_MACHINES) return;
    if (frame->kind == LISTFRAME_TAIL) tailcopy_take_tail(copy, machine, frame, now_ms);
    else if (frame->kind == LISTFRAME_TAIL_AT) tailcopy_take_at(copy, machine, frame, now_ms);
    else if (frame->kind == LISTFRAME_TAIL_DROP) tailcopy_take_drop(copy, machine, frame, now_ms);
}

static void tailcopy_drain_ring(tailcopy *copy, uint64_t now_ms) {
    uint32_t done = 0;
    while (copy->ring.count > 0u && done < TAILCOPY_RING_TURN) {
        uint32_t slot = copy->ring.first;
        listframe_rc res = listframe_read(copy->ring.bytes[slot], copy->ring.length[slot], &copy->parsed);
        copy->ring.first = (slot + 1u) % TAILCOPY_RING;
        copy->ring.count--;
        if (res == LISTFRAME_OK) tailcopy_frame(copy, copy->config.machine, &copy->parsed, now_ms);
        done++;
    }
}

static void tailcopy_refill(tailcopy *copy, uint64_t now_ms) {
    uint64_t elapsed = now_ms > copy->turn_ms ? now_ms - copy->turn_ms : 0u;
    if (elapsed > TAILCOPY_MS_SEC) elapsed = TAILCOPY_MS_SEC;
    copy->allowance += elapsed * TAILCOPY_RATE / TAILCOPY_MS_SEC;
    if (copy->allowance > TAILCOPY_BURST) copy->allowance = TAILCOPY_BURST;
    copy->turn_ms = now_ms;
}

uint32_t tailcopy_turn(tailcopy *copy, uint64_t now_ms, uint32_t frames) {
    if (copy == NULL) return 0;
    copy->in_turn = true;
    copy->frames = frames;
    copy->sent_turn = 0;
    tailcopy_refill(copy, now_ms);
    tailcopy_drop_turn(copy, now_ms);
    tailcopy_look_all(copy, now_ms);
    tailcopy_send_hash(copy, now_ms);
    tailcopy_take_hash(copy);
    tailcopy_send_asks(copy, now_ms);
    tailcopy_send_bytes(copy, now_ms);
    tailcopy_sync_all(copy, now_ms);
    tailcopy_drain_ring(copy, now_ms);
    tailcopy_check_late_all(copy, now_ms);
    copy->in_turn = false;
    return copy->sent_turn;
}
