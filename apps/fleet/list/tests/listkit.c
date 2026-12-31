#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/fleet/app/fleet_app.h"
#include "apps/fleet/list/tests/listkit.h"
#include "lib/mod/nodework/catalog/nodebook_book.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "systems/fleet/work/catalog/work_catalog.h"

enum {
    KIT_FILES = 4,
    KIT_KINDS = FLEET_PLAN_KINDS + 1,
    KIT_DATA_BYTES = 8388608,
    KIT_STORAGE_BYTES = KIT_DATA_BYTES + 65536,
    KIT_RUNS_MOST = 100,
    KIT_ROOM = 1000000,
    KIT_NEED = 1000,
    KIT_WALL_SECONDS = 1700000000,
    KIT_REPORT_BYTES = sizeof(nodework_report) + sizeof(nodework_seen)
};

static evhost kit_host;
static simfs_t kit_files;
static simclock_t kit_clock;
static simrng_t kit_random;
static rawfile_guard kit_guard;
static bool kit_locked;
static uint64_t kit_reports;
static _Alignas(8) evplan_kind kit_kinds[KIT_KINDS];
static _Alignas(16) unsigned char kit_storage[KIT_STORAGE_BYTES];

bool listkit_empty(void) {
    return simfs_init(&kit_files, (simfs_storage){kit_storage, sizeof kit_storage}, KIT_FILES, KIT_DATA_BYTES);
}

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    bool *held = context;
    (void)key;
    (void)deadline;
    if (*held) return PORTS_LOCK_E_BUSY;
    *held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    bool *held = context;
    *held = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    const bool *held = context;
    return *held;
}

static const ports_lock_ops_t lock_ops = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static bool take_order(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static bool settle(void) {
    evhost_rc result = EVHOST_OK;
    for (uint32_t run = 0; run < KIT_RUNS_MOST && result == EVHOST_OK; run++) {
        result = evhost_run(&kit_host, NULL);
        simclock_advance(&kit_clock, 1);
    }
    return result == EVHOST_IDLE;
}

bool listkit_open_again(const ev_application *application) {
    evhost_config config = fleet_host;
    config.application = application;
    config.tables.kinds = kit_kinds;
    config.tables.kind_cap = KIT_KINDS;
    config.files = simfs_port(&kit_files);
    config.lock = (ports_lock_t){.ops = &lock_ops, .ctx = &kit_locked};
    config.lock_key = core_str_from_cstr("events.lock");
    config.wall = simclock_wall_port(&kit_clock);
    config.random = simrng_port(&kit_random);
    config.outlet = (evhost_outlet){.deliver = take_order};
    config.guard = &kit_guard;
    return evhost_open(&kit_host, &config, NULL) == EVHOST_OK && settle();
}

bool listkit_open(const ev_application *application) {
    memset(&kit_host, 0, sizeof kit_host);
    memset(&kit_guard, 0, sizeof kit_guard);
    kit_locked = false;
    kit_reports = 0;
    simclock_init(&kit_clock, 1);
    simclock_wall_set(&kit_clock, KIT_WALL_SECONDS, 0);
    simrng_seed(&kit_random, 1);
    return listkit_empty() && listkit_open_again(application);
}

void listkit_close(void) {
    evhost_close(&kit_host);
}

static bool push(uint16_t kind, const void *payload, uint32_t bytes) {
    evhost_input input = {.system = FLEET_HEAD, .kind = kind, .len = bytes, .payload = payload};
    return evhost_push(&kit_host, &input) == EVHOST_OK && settle();
}

static nodework_demand figures(uint32_t amount) {
    return (nodework_demand){.memory_bytes = amount, .disk_bytes = amount, .network_bytes = amount, .cpu_milli = amount,
                             .disk_operations = amount};
}

bool listkit_report(uint16_t node, const nodework_seen *seen) {
    static _Alignas(8) unsigned char record[KIT_REPORT_BYTES];
    nodework_report report = {.boot = 1, .starts = 1, .size = figures(KIT_ROOM), .node = node, .count = seen != NULL};
    uint32_t bytes = sizeof report;
    kit_reports++;
    report.number = kit_reports;
    memcpy(record, &report, sizeof report);
    if (seen != NULL) {
        memcpy(record + sizeof report, seen, sizeof *seen);
        bytes = sizeof record;
    }
    return push(WORK_REPORT, record, bytes);
}

bool listkit_health(uint16_t node, uint8_t health) {
    nodework_node_changed changed = {.node = node, .health = health};
    return push(WORK_NODE_CHANGED, &changed, sizeof changed);
}

bool listkit_join(uint16_t node) {
    return listkit_report(node, NULL) && listkit_health(node, NODEWORK_HEALTHY);
}

uint64_t listkit_want(uint8_t work_class) {
    uint64_t number = evhost_next_seq(&kit_host, FLEET_HEAD);
    nodework_job_wanted wanted = {.demand = figures(KIT_NEED), .wall_limit_ms = KIT_NEED, .run_ms = UINT32_MAX,
                                  .processor_ms = UINT32_MAX, .work_class = work_class};
    memset(wanted.spec_digest, LISTKIT_SPEC_FILL, sizeof wanted.spec_digest);
    return push(WORK_JOB_WANTED, &wanted, sizeof wanted) ? number : 0;
}

bool listkit_try_on(uint64_t job, uint16_t node, nodework_key *key) {
    uint32_t bytes = 0;
    const nodebook_state *book = evhost_state(&kit_host, FLEET_HEAD, evhost_selector(&kit_host, FLEET_HEAD, "nodework.book"), &bytes);
    if (book == NULL || bytes != sizeof *book) return false;
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &book->tries[index];
        if (!nodebook_try_open(row) || row->job != job || row->node != node) continue;
        *key = row->key;
        return true;
    }
    return false;
}

bool listkit_refuse(const nodework_key *key, uint16_t node) {
    nodework_refused refused = {.key = *key, .node = node, .reason = NODEWORK_STOPPED};
    return push(WORK_REFUSED, &refused, sizeof refused);
}

static bool end_twice(uint64_t job) {
    nodework_seen first = {.phase = NODEWORK_RUNNING};
    nodework_seen second = {.phase = NODEWORK_ENDED, .cause = NODEWORK_CAUSE_EXIT, .code = 7};
    memset(second.result_digest, LISTKIT_RESULT_FILL, sizeof second.result_digest);
    if (!listkit_try_on(job, 2, &first.key) || !listkit_report(2, &first) || !listkit_health(2, NODEWORK_AWAY)) return false;
    if (!listkit_try_on(job, 3, &second.key) || !listkit_report(3, &second) || !listkit_health(2, NODEWORK_HEALTHY)) return false;
    second.key = first.key;
    return listkit_report(2, &second);
}

static bool refuse_until_dropped(uint64_t job) {
    for (uint32_t turn = 0; turn < NODEBOOK_FAILURES_MOST; turn++) {
        nodework_key key;
        if (!listkit_try_on(job, 2, &key) || !listkit_refuse(&key, 2)) return false;
    }
    return true;
}

bool listkit_write_log(void) {
    bool written = listkit_open(&fleet_application) && listkit_join(2) && listkit_join(3) && end_twice(listkit_want(NODEWORK_PURE)) &&
                   refuse_until_dropped(listkit_want(NODEWORK_EXCLUSIVE));
    listkit_close();
    return written;
}

bool listkit_read(listkit_file *file) {
    ports_kfs_t files = simfs_port(&kit_files);
    memset(file, 0, sizeof *file);
    return files.ops->read_all(files.ctx, fleet_host.file_name, (ports_room_t){file->bytes, sizeof file->bytes}, &file->length) == PORTS_KFS_OK;
}

bool listkit_put(const listkit_file *file) {
    ports_kfs_t files = simfs_port(&kit_files);
    if (!listkit_empty()) return false;
    return files.ops->replace(files.ctx, fleet_host.file_name, (ports_bytes_t){file->bytes, file->length}, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

static bool see_record(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static bool open_new(rawfile *file) {
    rawfile_opened opened;
    rawfile_open_args args = {.files = simfs_port(&kit_files), .random = simrng_port(&kit_random), .name = fleet_host.file_name,
                              .guard = &kit_guard, .group_max = fleet_host.group_bytes, .buffer = fleet_host.memory.bytes,
                              .buffer_bytes = fleet_host.group_bytes + RAWFILE_COMMIT_BYTES, .visit = see_record};
    memset(&kit_guard, 0, sizeof kit_guard);
    simrng_seed(&kit_random, 1);
    if (!listkit_empty()) return false;
    return rawfile_open(file, &args, &opened) == RAWFILE_OK;
}

bool listkit_put_event(uint16_t kind, const void *payload, uint32_t bytes) {
    rawfile file;
    unsigned char *group = fleet_host.memory.bytes;
    uint32_t most = fleet_host.group_bytes + RAWFILE_COMMIT_BYTES;
    rawfile_event event = {.system = FLEET_HEAD + 1, .head = {.len = bytes, .kind = kind, .seq = 1}};
    uint32_t used;
    bool sealed;
    if (!open_new(&file)) return false;
    memset(group, 0, most);
    used = rawfile_put_event(group, most, &event);
    memcpy(group + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, payload, bytes);
    sealed = used > 0 && rawfile_seal(group, used) && rawfile_commit(&file, group, used, most) == RAWFILE_OK;
    rawfile_close(&file);
    return sealed;
}

uint64_t listkit_steps(void) {
    return simfs_steps(&kit_files);
}

static bool keep_text(void *context, const char *text, size_t length) {
    listkit_text *kept = context;
    if (kept->length + length >= kept->most) return false;
    memcpy(kept->text + kept->length, text, length);
    kept->length += length;
    return true;
}

fleetlist_args listkit_args(listkit_text *text) {
    memset(text, 0, sizeof *text);
    text->most = sizeof text->text;
    return (fleetlist_args){.files = simfs_port(&kit_files), .write = keep_text, .context = text};
}

fleetlist_rc listkit_list(fleetlist *list, listkit_text *text) {
    fleetlist_args args = listkit_args(text);
    return fleetlist_run(list, &args);
}
