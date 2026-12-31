#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/drv/nodekeep/tests/nodekeep_world.h"
#include "lib/sim/testfit/testfit.h"

enum { SEED = 903, FILE_MODE = 0600, PER_SECOND = 1000, ROOMY = 1000000 };

attemptfile_key world_key(uint64_t seq) {
    return (attemptfile_key){.seq = seq, .cluster = WORLD_CLUSTER, .epoch = WORLD_EPOCH};
}

static world_life *life_of(world *place, uint64_t seq) {
    return &place->lives[seq % WORLD_KEYS];
}

static bool write_name(world *place, const char *name, size_t bytes) {
    const ports_kfs_t disk = simfs_port(&place->machine.disk);
    const core_str_t file = core_str_from_cstr(name);
    if (disk.ops->replace(disk.ctx, file, (ports_bytes_t){place->bytes, bytes}, FILE_MODE) == PORTS_KFS_OK) return true;
    if (!place->keeps_disk) return false;
    place->node_killed = true;
    return simfs_revive(&place->machine.disk) && disk.ops->replace(disk.ctx, file, (ports_bytes_t){place->bytes, bytes}, FILE_MODE) == PORTS_KFS_OK;
}

static bool write_kind(world *place, uint64_t seq, attemptfile_kind kind, size_t bytes) {
    const attemptfile_key key = world_key(seq);
    char name[ATTEMPTFILE_NAME_BYTES];
    return attemptfile_name_write(name, &key, kind) && write_name(place, name, bytes);
}

bool world_write_spec(world *place, uint64_t seq) {
    const attemptfile_spec spec = {.key = world_key(seq), .job = seq, .wall_limit_ms = ROOMY, .demand = {.memory_bytes = 1}, .spec_digest = {1}};
    return attemptfile_spec_write(place->bytes, &spec) && write_kind(place, seq, ATTEMPTFILE_SPEC, ATTEMPTFILE_SPEC_BYTES);
}

bool world_write_started(world *place, uint64_t seq, uint64_t boot) {
    const attemptfile_started started = {.key = world_key(seq), .boot = boot};
    return attemptfile_started_write(place->bytes, &started) && write_kind(place, seq, ATTEMPTFILE_STARTED, ATTEMPTFILE_STARTED_BYTES);
}

bool world_write_end(world *place, uint64_t seq, uint32_t cause, int32_t code) {
    const attemptfile_end end = {.key = world_key(seq), .cause = cause, .code = code, .cpu_ms = 5, .peak_kib = 6, .result_digest = {9}};
    return attemptfile_end_write(place->bytes, &end) && write_kind(place, seq, ATTEMPTFILE_END, ATTEMPTFILE_END_BYTES);
}

bool world_write_under(world *place, uint64_t seq, attemptfile_kind kind, uint64_t name_seq) {
    const bool good = kind == ATTEMPTFILE_SPEC      ? world_write_spec(place, seq)
                      : kind == ATTEMPTFILE_STARTED ? world_write_started(place, seq, place->machine.boot)
                                                    : world_write_end(place, seq, ATTEMPTFILE_CAUSE_EXIT, 0);
    const size_t bytes = kind == ATTEMPTFILE_SPEC      ? ATTEMPTFILE_SPEC_BYTES
                         : kind == ATTEMPTFILE_STARTED ? ATTEMPTFILE_STARTED_BYTES
                                                       : ATTEMPTFILE_END_BYTES;
    return good && write_kind(place, name_seq, kind, bytes);
}

bool world_write_closed(world *place, uint64_t seq) {
    const attemptfile_key key = world_key(seq);
    place->closed = (attemptfile_closed){0};
    return attemptfile_close(&place->closed, &key) && attemptfile_closed_write(place->bytes, &place->closed) &&
           write_name(place, "closed", ATTEMPTFILE_CLOSED_BYTES);
}

bool world_write_text(world *place, const char *name, const char *text) {
    memcpy(place->bytes, text, strlen(text));
    return write_name(place, name, strlen(text));
}

bool world_holds_text(world *place, const char *name, const char *text) {
    size_t bytes = 0;
    const simfs_read read = {place->bytes, sizeof place->bytes, &bytes};
    return simfs_read_all(&place->machine.disk, core_str_from_cstr(name), &read) == PORTS_KFS_OK && bytes == strlen(text) &&
           memcmp(place->bytes, text, bytes) == 0;
}

bool world_holds(world *place, uint64_t seq, attemptfile_kind kind) {
    const attemptfile_key key = world_key(seq);
    char name[ATTEMPTFILE_NAME_BYTES];
    size_t bytes = 0;
    if (!attemptfile_name_write(name, &key, kind)) return false;
    return simfs_read_all(&place->machine.disk, core_str_from_cstr(name), &(simfs_read){place->bytes, sizeof place->bytes, &bytes}) == PORTS_KFS_OK;
}

bool world_erase(world *place, uint64_t seq, attemptfile_kind kind) {
    const attemptfile_key key = world_key(seq);
    char name[ATTEMPTFILE_NAME_BYTES];
    return attemptfile_name_write(name, &key, kind) && simfs_remove(&place->machine.disk, core_str_from_cstr(name)) == PORTS_KFS_OK;
}

bool world_is_closed(world *place, uint64_t seq) {
    const attemptfile_key key = world_key(seq);
    size_t bytes = 0;
    const simfs_read read = {place->bytes, sizeof place->bytes, &bytes};
    if (simfs_read_all(&place->machine.disk, core_str_from_cstr("closed"), &read) != PORTS_KFS_OK) return false;
    return attemptfile_closed_read((core_str_t){(const char *)place->bytes, bytes}, &place->closed) &&
           attemptfile_is_closed(&place->closed, &key);
}

static bool begins(void *context, uint64_t seq) {
    world *place = context;
    if (!world_write_started(place, seq, place->machine.boot)) return false;
    life_of(place, seq)->begun++;
    return true;
}

static void ends(void *context, uint64_t seq, const boxsim_end *end) {
    world *place = context;
    if (world_write_end(place, seq, (uint32_t)end->cause + ATTEMPTFILE_CAUSE_EXIT, (int32_t)end->code)) life_of(place, seq)->over++;
}

bool world_appear(world *place, uint64_t seq) {
    const boxsim_limits limits = {.memory_bytes = ROOMY, .disk_bytes = ROOMY, .wall_ms = 0};
    boxsim_script script = {.step_count = 1, .start_ms = place->start_ms, .endless = place->endless, .code = 7};
    script.steps[0].work[BOXSIM_NETWORK] = place->endless ? 0u : place->run_ms;
    script.steps[0].most[BOXSIM_NETWORK] = PER_SECOND;
    if (life_of(place, seq)->leftover || boxsim_start(&place->boxes, seq, &limits, &script) != BOXSIM_OK) return false;
    life_of(place, seq)->leftover = true;
    return true;
}

static bool start_over(world *place, uint64_t seq) {
    if (boxsim_state_of(&place->boxes, seq) == BOXSIM_GONE) life_of(place, seq)->leftover = false;
    return world_appear(place, seq);
}

bool world_box_start(void *context, const attemptfile_spec *spec) {
    world *place = context;
    place->starts++;
    return !place->refuses_start && start_over(place, spec->key.seq);
}

void world_box_stop(void *context, const attemptfile_key *key) {
    world *place = context;
    place->stops++;
    place->held_stop = key->seq;
    if (!place->holds_stops) world_let_stop(place);
}

nodekeep_box world_box_state(void *context, const attemptfile_key *key) {
    world *place = context;
    boxsim_state state;
    if (key->cluster != WORLD_CLUSTER || key->epoch != WORLD_EPOCH) return NODEKEEP_BOX_ALIVE;
    if (key->seq == place->late_seq && world_is_closed(place, key->seq)) {
        place->late_seq = 0;
        if (life_of(place, key->seq)->begun == 0u) testfit_sure(start_over(place, key->seq));
    }
    state = boxsim_state_of(&place->boxes, key->seq);
    if (state == BOXSIM_GONE) return NODEKEEP_BOX_GONE;
    return state == BOXSIM_STARTING ? NODEKEEP_BOX_STARTING : NODEKEEP_BOX_ALIVE;
}

uint32_t world_box_list(void *context, attemptfile_key *keys, uint32_t capacity) {
    const world *place = context;
    uint64_t names[BOXSIM_BOXES];
    uint32_t count = boxsim_list(&place->boxes, names, capacity < BOXSIM_BOXES ? capacity : BOXSIM_BOXES);
    for (uint32_t index = 0; index < count; index++) keys[index] = world_key(names[index]);
    if (place->stranger.seq != 0u && count < capacity) {
        keys[count] = place->stranger;
        count++;
    }
    return place->counts_too_many ? 2u * capacity : count;
}

bool world_box_forget(void *context, const attemptfile_key *key) {
    world *place = context;
    if (place->refuses_forget || boxsim_state_of(&place->boxes, key->seq) != BOXSIM_GONE) return false;
    life_of(place, key->seq)->forgotten++;
    life_of(place, key->seq)->leftover = false;
    if (life_of(place, key->seq)->begun > 0u && !world_holds(place, key->seq, ATTEMPTFILE_END)) place->forgot_without_end = true;
    return true;
}

static const nodekeep_boxes_ops world_boxes_ops = {
    world_box_start, world_box_stop, world_box_state, world_box_list, world_box_forget};

nodekeep_boxes world_port(world *place) {
    return (nodekeep_boxes){place, &world_boxes_ops};
}

static const boxsim_hooks_ops world_box_ops = {.started = begins, .ended = ends};

bool world_open(world *place) {
    simrng_t random;
    memset(place, 0, sizeof *place);
    place->run_ms = 1000;
    simrng_seed(&random, SEED);
    return boxsim_init(&place->boxes, &machinesim_profiles[0], &(boxsim_hooks){place, &world_box_ops}, 0) &&
           machinesim_init(&place->machine, &(machinesim_setup){.profile = &machinesim_profiles[0],
                                                                .random = &random,
                                                                .storage = place->storage,
                                                                .storage_bytes = sizeof place->storage,
                                                                .content_bytes = WORLD_CONTENT,
                                                                .files = WORLD_FILES});
}

bool world_reboot(world *place) {
    if (machinesim_is_up(&place->machine) && !machinesim_crash(&place->machine)) return false;
    boxsim_crash(&place->boxes);
    place->held_stop = 0;
    return machinesim_start(&place->machine);
}

bool world_revive(world *place) {
    return simfs_revive(&place->machine.disk);
}

void world_advance(world *place, uint64_t milliseconds) {
    const uint64_t until_ms = place->boxes.now_ms + milliseconds;
    machinesim_advance(&place->machine, until_ms);
    boxsim_advance(&place->boxes, until_ms);
}

void world_let_stop(world *place) {
    const bool stands = place->held_stop != 0u && boxsim_state_of(&place->boxes, place->held_stop) != BOXSIM_GONE;
    if (stands) testfit_sure(boxsim_stop(&place->boxes, place->held_stop));
    place->held_stop = 0;
}
