#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/drv/nodeframe/nodeframe.h"
#include "lib/sim/fleetsim/tests/fleetkit.h"
#include "lib/sim/fleetsim/tests/fleetkit_app.h"

enum { DISK_BYTES = 8388608, WALL_SEC = 1700000000, SECOND_MS = 1000, CORES_MILLI = 2000, CODES = 3, NODE_FILES_LEFT = 2,
       LINK_LEAST_MS = 1, LINK_MOST_MS = 20, FILES_LISTED = 4, SCRIPT_SEED = 905, SUM_FACTOR = 31 };

#define MEMORY_BYTES 4000000000ull

fleetkit fleetkit_world;

static _Alignas(16) unsigned char head_disk[DISK_BYTES];

static fleetkit_try *try_of(fleetkit *kit, uint64_t seq) {
    uint32_t index = 0;
    while (index < kit->try_count && kit->tries[index].seq != seq) index++;
    if (index == kit->try_count && index < FLEETKIT_TRIES - 1u) kit->try_count++;
    kit->tries[index].seq = seq;
    return &kit->tries[index];
}

static fleetkit_job *job_of(fleetkit *kit, uint64_t number) {
    for (uint32_t index = 0; index < kit->job_count; index++) {
        if (kit->jobs[index].number == number) return &kit->jobs[index];
    }
    kit->strangers++;
    return &kit->jobs[0];
}

static bool find_end(const fleetsim_note *note, nodework_report *report, nodework_seen *seen) {
    nodeframe_body body;
    if (nodeframe_read(note->bytes, note->len, &body) != NODEFRAME_OK || body.entry != NODEFRAME_REPORT) return false;
    memcpy(report, body.bytes, sizeof *report);
    for (uint32_t offset = sizeof *report; offset < body.len; offset += sizeof *seen) {
        memcpy(seen, body.bytes + offset, sizeof *seen);
        if (seen->phase == NODEWORK_ENDED) return true;
    }
    return false;
}

static void forge_order(fleetkit *kit, const nodework_want *want) {
    const nodeframe_body body = {(const unsigned char *)want, sizeof *want, NODEFRAME_WANT};
    kit->forged.path = (netsim_path){FLEETSIM_HEAD, want->node};
    if (nodeframe_write(kit->forged.bytes, &kit->forged.len, &body) != NODEFRAME_OK) kit->strangers++;
    if (netsim_send(&kit->fleet.net, &kit->forged, kit->fleet.world_ms) != NETSIM_OK) kit->strangers++;
}

static void on_report(fleetkit *kit, const fleetsim_note *note) {
    nodework_report report;
    nodework_seen seen;
    if (note->host != FLEETSIM_HEAD && note->what == FLEETSIM_SENT && kit->forges && find_end(note, &report, &seen)) {
        forge_order(kit, &(nodework_want){.key = seen.key, .node = report.node, .verb = NODEWORK_FORGET});
    }
    if (note->host == FLEETSIM_HEAD && note->what == FLEETSIM_TAKEN && kit->die_at_step != 0 && find_end(note, &report, &seen)) {
        if (!simfs_fault(&kit->fleet.machines[FLEETSIM_HEAD].disk, &(simfs_fault_t){SIMFS_FAULT_DIE, kit->die_at_step})) kit->strangers++;
        kit->die_at_step = 0;
    }
}

static void on_stored(fleetkit *kit, const fleetsim_note *note) {
    nodework_ended ended;
    fleetkit_job *job;
    if (note->number <= kit->last_stored) return;
    kit->last_stored = note->number;
    if (note->kind != FLEETKIT_ENDED) return;
    memcpy(&ended, note->bytes, sizeof ended);
    job = job_of(kit, ended.job);
    job->closed++;
    if (ended.is_result == 0) return;
    job->results++;
    job->code = ended.code;
    job->digest = ended.result_digest[0];
}

static void on_begun(fleetkit_try *row, const fleetsim_note *note) {
    row->begun++;
    row->host = note->host;
    row->begun_ms = note->world_ms;
}

static void on_ended(fleetkit_try *row, const fleetsim_note *note) {
    row->ended++;
    row->ended_ms = note->world_ms;
}

static void on_order(fleetkit *kit, const fleetsim_note *note) {
    nodeframe_body body;
    nodework_want want;
    fleetkit_try *row;
    if (nodeframe_read(note->bytes, note->len, &body) != NODEFRAME_OK || body.entry != NODEFRAME_WANT) return;
    memcpy(&want, body.bytes, sizeof want);
    if (want.verb != NODEWORK_RUN) return;
    row = try_of(kit, want.key.seq);
    if (row->ordered_ms == 0) row->ordered_ms = note->world_ms;
}

static void on_beat(fleetkit_host *from, const fleetsim_note *note) {
    nodeframe_body body;
    nodework_beat beat;
    if (nodeframe_read(note->bytes, note->len, &body) != NODEFRAME_OK || body.entry != NODEFRAME_BEAT) return;
    memcpy(&beat, body.bytes, sizeof beat);
    if (beat.own_ms < from->beat_ms) from->backwards++;
    from->beat_ms = beat.own_ms;
}

static void on_way(fleetkit *kit, const fleetsim_note *note) {
    fleetkit_host *from = &kit->from[note->number];
    const uint64_t silence_ms = note->world_ms - from->taken_ms;
    if (note->host != FLEETSIM_HEAD) {
        kit->from[note->host].orders++;
        return;
    }
    if (silence_ms > from->longest_silence_ms) from->longest_silence_ms = silence_ms;
    from->taken_ms = note->world_ms;
    from->taken_sum = from->taken_sum * SUM_FACTOR + note->world_ms;
    from->taken++;
    on_beat(from, note);
}

static void on_process(fleetkit *kit, const fleetsim_note *note) {
    if (note->what == FLEETSIM_TAKEN) on_way(kit, note);
    if (note->what == FLEETSIM_OPENED) kit->from[note->host].opened++;
    if (note->what == FLEETSIM_STOPPED) kit->from[note->host].stopped++;
    if (note->what == FLEETSIM_FAULTED) kit->faulted[note->number]++;
}

static void on_turn(fleetkit *kit, const fleetsim_note *note) {
    if (note->world_ms - kit->last_turn_ms > kit->longest_gap_ms) kit->longest_gap_ms = note->world_ms - kit->last_turn_ms;
    kit->last_turn_ms = note->world_ms;
    kit->turns++;
}

static void count_frames(fleetkit *kit, const fleetsim_note *note) {
    if (note->host != FLEETSIM_HEAD) return;
    if (note->what == FLEETSIM_SENT && note->number == 1u) kit->sent_to_first++;
    if (note->what == FLEETSIM_TAKEN && kit->turns != 0 && kit->last_turn_ms == note->world_ms) kit->late_frames++;
}

static bool acts(const fleetsim_note *note) {
    return note->what == FLEETSIM_TAKEN || note->what == FLEETSIM_SENT || note->what == FLEETSIM_TURNED;
}

static bool can_act(fleetkit *kit, uint16_t host) {
    const bool is_up = host == FLEETSIM_HEAD ? kit->fleet.head.up : kit->fleet.nodes[host].up;
    return is_up && machinesim_runs(&kit->fleet.machines[host]);
}

static void on_act(fleetkit *kit, const fleetsim_note *note) {
    if (note->what == FLEETSIM_MISSED) kit->missed++;
    if (acts(note) && !can_act(kit, note->host)) kit->impossible_acts++;
    if (kit->order_at_ms == 0 || note->world_ms != kit->order_at_ms || kit->order_count == FLEETKIT_ORDER) return;
    if (acts(note) || note->what == FLEETSIM_BEGAN) {
        kit->order[kit->order_count] = note->what;
        kit->order_count++;
    }
}

static void watch(void *context, const fleetsim_note *note) {
    fleetkit *kit = context;
    on_act(kit, note);
    on_process(kit, note);
    if (note->what == FLEETSIM_BEGAN) on_begun(try_of(kit, note->number), note);
    if (note->what == FLEETSIM_ENDED) on_ended(try_of(kit, note->number), note);
    if (note->what == FLEETSIM_STORED) on_stored(kit, note);
    if (note->what == FLEETSIM_SENT || note->what == FLEETSIM_TAKEN) on_report(kit, note);
    if (note->what == FLEETSIM_TAKEN && note->host != FLEETSIM_HEAD) on_order(kit, note);
    count_frames(kit, note);
    if (note->what == FLEETSIM_TURNED) on_turn(kit, note);
}

static const boxsim_script *script_of(void *context, const attemptfile_spec *spec) {
    const fleetkit *kit = context;
    return &kit->scripts[spec->spec_digest[0] % FLEETKIT_JOBS];
}

static bool open_world(uint64_t seed, uint32_t hosts, const fleetsim_fault *faults, uint32_t count) {
    static machinesim_profile profiles[FLEETSIM_HOSTS];
    fleetsim_setup setup = {.seed = seed, .wall_sec = WALL_SEC, .hosts = hosts, .cluster = FLEETKIT_CLUSTER, .profiles = profiles,
                            .link = {.least_ms = LINK_LEAST_MS, .most_ms = LINK_MOST_MS, .ordered = true},
                            .caller = {&fleetkit_world, script_of, watch}, .kinds = fleetkit_app_kinds(),
                            .disk = {head_disk, sizeof head_disk}, .faults = faults, .fault_count = count};
    memset(&fleetkit_world, 0, sizeof fleetkit_world);
    for (uint32_t host = 0; host < FLEETSIM_HOSTS; host++) profiles[host] = machinesim_profiles[host % MACHINESIM_PROFILES];
    setup.core = fleetkit_app_config(FLEETKIT_CLUSTER, FLEETKIT_INBOX);
    return fleetsim_init(&fleetkit_world.fleet, &setup);
}

bool fleetkit_open(uint64_t seed, uint32_t hosts) {
    return open_world(seed, hosts, NULL, 0);
}

bool fleetkit_open_with(uint32_t hosts, const fleetsim_fault *faults, uint32_t count) {
    return open_world(SCRIPT_SEED, hosts, faults, count);
}

bool fleetkit_ask(uint32_t cpu_ms, uint32_t start_ms) {
    fleetkit *kit = &fleetkit_world;
    const uint32_t index = kit->job_count;
    nodework_job_wanted wanted = {.demand = {.memory_bytes = MEMORY_BYTES, .cpu_milli = CORES_MILLI}, .wall_limit_ms = FLEETKIT_WALL_MS,
                                  .work_class = kit->exclusive ? NODEWORK_EXCLUSIVE : NODEWORK_PURE};
    boxsim_script *script = &kit->scripts[index];
    if (index == FLEETKIT_JOBS) return false;
    memcpy(wanted.spec_digest, &index, sizeof index);
    wanted.spec_digest[sizeof wanted.spec_digest - 1u] = 1;
    *script = (boxsim_script){.step_count = 1, .start_ms = start_ms, .code = index % CODES, .digest = index + 1u};
    script->steps[0].work[BOXSIM_CPU] = cpu_ms;
    script->steps[0].most[BOXSIM_CPU] = CORES_MILLI;
    script->steps[0].memory_bytes = MEMORY_BYTES;
    kit->job_count++;
    kit->jobs[index].number = fleetsim_ask(&kit->fleet, &wanted);
    return kit->jobs[index].number != 0;
}

bool fleetkit_run(uint32_t seconds) {
    fleetsim *fleet = &fleetkit_world.fleet;
    return fleetsim_run_to(fleet, fleet->world_ms + (uint64_t)seconds * SECOND_MS);
}

bool fleetkit_restart(uint16_t host) {
    fleetsim_kill(&fleetkit_world.fleet, host);
    return fleetsim_start(&fleetkit_world.fleet, host);
}

bool fleetkit_revive(uint16_t host) {
    fleetsim *fleet = &fleetkit_world.fleet;
    return simfs_revive(&fleet->machines[host].disk) && fleetsim_start(fleet, host);
}

void fleetkit_forge_stop(uint16_t node, uint64_t seq) {
    const nodework_want want = {.key = {.seq = seq, .cluster = FLEETKIT_CLUSTER, .epoch = NODEBOOK_EPOCH}, .node = node, .verb = NODEWORK_STOP};
    forge_order(&fleetkit_world, &want);
}

const nodebook_state *fleetkit_book(void) {
    return fleetkit_app_book();
}

uint32_t fleetkit_begun(void) {
    uint32_t begun = 0;
    for (uint32_t index = 0; index < fleetkit_world.try_count; index++) begun += fleetkit_world.tries[index].begun;
    return begun;
}

bool fleetkit_no_key_began_twice(void) {
    bool good = true;
    for (uint32_t index = 0; index < fleetkit_world.try_count; index++) good = good && fleetkit_world.tries[index].begun <= 1u;
    return good;
}

bool fleetkit_each_job_has_its_result(void) {
    const fleetkit *kit = &fleetkit_world;
    bool good = kit->job_count != 0 && kit->strangers == 0;
    for (uint32_t index = 0; index < kit->job_count; index++) {
        const fleetkit_job *job = &kit->jobs[index];
        good = good && job->results == 1u && job->code == (int32_t)(index % CODES) && job->digest == index + 1u;
    }
    return good;
}

bool fleetkit_each_job_ended_once(void) {
    const fleetkit *kit = &fleetkit_world;
    bool good = kit->try_count == kit->job_count && fleetkit_each_job_has_its_result();
    for (uint32_t index = 0; index < kit->try_count; index++) {
        good = good && kit->tries[index].begun == 1u && kit->tries[index].ended == 1u;
    }
    for (uint32_t index = 0; index < kit->job_count; index++) good = good && kit->jobs[index].closed == 1u;
    return good;
}

uint64_t fleetkit_boot_of_box(uint16_t host, uint64_t seq) {
    const ports_kfs_t disk = simfs_port(&fleetkit_world.fleet.machines[host].disk);
    const attemptfile_key key = {.seq = seq, .cluster = FLEETKIT_CLUSTER, .epoch = NODEBOOK_EPOCH};
    attemptfile_started started = {0};
    char name[ATTEMPTFILE_NAME_BYTES];
    char bytes[ATTEMPTFILE_STARTED_BYTES];
    size_t len = 0;
    if (!attemptfile_name_write(name, &key, ATTEMPTFILE_STARTED)) return 0;
    if (disk.ops->read_all(disk.ctx, core_str_from_cstr(name), (ports_room_t){bytes, sizeof bytes}, &len) != PORTS_KFS_OK) return 0;
    return attemptfile_started_read((core_str_t){bytes, len}, &started) ? started.boot : 0;
}

static uint32_t files_on(uint16_t host) {
    const ports_kfs_t disk = simfs_port(&fleetkit_world.fleet.machines[host].disk);
    ports_kfs_dirent_t listing[FILES_LISTED];
    uint32_t count = 0;
    bool more = false;
    if (disk.ops->list(disk.ctx, core_str_from_cstr(""), (ports_kfs_page_t){listing, FILES_LISTED, &count, &more}) != PORTS_KFS_OK) return 0;
    return count;
}

bool fleetkit_is_empty(void) {
    const nodebook_state *book = fleetkit_app_book();
    bool good = true;
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) good = good && book->jobs[index].phase == NODEBOOK_JOB_FREE;
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) good = good && book->tries[index].phase == NODEBOOK_FREE;
    for (uint16_t host = 1; host < fleetkit_world.fleet.setup.hosts; host++) good = good && files_on(host) <= NODE_FILES_LEFT;
    return good;
}

bool fleetkit_work_is_done(void) {
    return fleetkit_each_job_has_its_result() && fleetkit_no_key_began_twice() && fleetkit_is_empty() && fleetkit_world.fleet.stops == 0;
}

bool fleetkit_folds_same(void) {
    fleetsim_kill(&fleetkit_world.fleet, FLEETSIM_HEAD);
    return fleetkit_app_folds_same(simfs_port(&fleetkit_world.fleet.machines[FLEETSIM_HEAD].disk));
}
