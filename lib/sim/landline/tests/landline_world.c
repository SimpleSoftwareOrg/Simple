#include "lib/sim/landline/landline_world.h"

#include <stddef.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/catalog/landing_checks.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum {
    WORLD_FILE = 50331648,
    WORLD_FILE_ROOM = 110100480,
    WORLD_MEMORY = 20971520,
    WORLD_STEP = 16777216,
    WORLD_BLOBS = 8192,
    WORLD_ARENA = 50331648,
    WORLD_JOBS = 64,
    WORLD_JOB_BYTES = 256,
    WORLD_START_S = 1798100000,
    WORLD_PLAN = 1024
};

typedef struct world_blob {
    uint8_t hash[LANDING_DIGEST_BYTES];
    uint32_t place;
    uint32_t length;
} world_blob;

typedef struct world_job {
    uint32_t due_s;
    uint16_t kind;
    uint16_t bytes;
    _Alignas(8) unsigned char payload[WORLD_JOB_BYTES];
} world_job;

typedef struct world_state {
    evhost host;
    simfs_t files;
    simclock_t clock;
    simrng_t random;
    rawfile_guard guard;
    order_world_port port;
    uint32_t now_s;
    uint32_t started_s;
    uint32_t tick_s;
    uint32_t blob_count;
    uint32_t arena_used;
    uint32_t job_count;
    uint32_t refused;
    uint32_t text_bytes;
    uint32_t pushes;
    uint32_t restart_at;
    uint64_t text_stream;
    bool lock_held;
    world_blob blobs[WORLD_BLOBS];
    world_job jobs[WORLD_JOBS];
    char text[ORDER_WORLD_TEXT_BYTES * 4];
    char arena[WORLD_ARENA];
} world_state;

static world_state world;
static intake_book intake_before;
static order_book order_before;
static order_world_end program_end;
static order_world_built built;
static _Alignas(16) unsigned char file_room[WORLD_FILE_ROOM];
static _Alignas(8) unsigned char host_memory[WORLD_MEMORY];
static struct {
    intake_scratch intake;
    hands_scratch hands;
    order_scratch order;
} scratch;
static const ev_application *application;
static evplan_kind plan_kinds[WORLD_PLAN];
static evplan_ref plan_refs[WORLD_PLAN];
static evplan_instance plan_instances[WORLD_PLAN / 64];

static ports_lock_err_t take_lock(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (world.lock_held) return PORTS_LOCK_E_BUSY;
    world.lock_held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t give_lock(void *context) {
    (void)context;
    world.lock_held = false;
    return PORTS_LOCK_OK;
}

static bool holds_lock(void *context) {
    (void)context;
    return world.lock_held;
}

static const ports_lock_ops_t lock_ops = {take_lock, give_lock, holds_lock};

static ports_kfs_err_t much_room(void *context, uint64_t *bytes) {
    (void)context;
    *bytes = UINT64_MAX / 2;
    return PORTS_KFS_OK;
}

static ports_kfs_t files_with_room(void) {
    static ports_kfs_ops_t roomy;
    ports_kfs_t files = simfs_port(&world.files);
    roomy = *files.ops;
    roomy.free_bytes = much_room;
    files.ops = &roomy;
    return files;
}

static bool find_blob(const uint8_t *hash, core_str_t *text) {
    for (uint32_t index = world.blob_count; index > 0; index--) {
        const world_blob *blob = &world.blobs[index - 1];
        if (memcmp(blob->hash, hash, sizeof blob->hash) != 0) continue;
        *text = (core_str_t){world.arena + blob->place, blob->length};
        return true;
    }
    return false;
}

static const unsigned char *blob_window(void *context, const unsigned char *hash, uint32_t *bytes) {
    core_str_t text;
    (void)context;
    if (!find_blob(hash, &text)) return NULL;
    *bytes = testfit_u32(text.len);
    return (const unsigned char *)text.ptr;
}

static void keep_blob(const char *text, uint32_t length, uint8_t hash[LANDING_DIGEST_BYTES]) {
    core_str_t known;
    memset(hash, 0, LANDING_DIGEST_BYTES);
    if (length == 0 || !sha256_of(text, length, hash) || find_blob(hash, &known)) return;
    if (world.blob_count == WORLD_BLOBS || length > WORLD_ARENA - world.arena_used) return;
    world_blob *blob = &world.blobs[world.blob_count];
    memcpy(blob->hash, hash, sizeof blob->hash);
    memcpy(world.arena + world.arena_used, text, length);
    blob->place = world.arena_used;
    blob->length = length;
    world.arena_used += length;
    world.blob_count++;
}

static void add_job(uint32_t after_s, uint16_t kind, const void *payload, uint32_t bytes) {
    if (world.job_count == WORLD_JOBS || bytes > WORLD_JOB_BYTES) {
        world.refused++;
        return;
    }
    world_job *job = &world.jobs[world.job_count];
    *job = (world_job){.due_s = world.now_s + after_s, .kind = kind, .bytes = bytes & UINT16_MAX};
    memcpy(job->payload, payload, bytes);
    world.job_count++;
}

static void take_part(const unsigned char *payload) {
    io_blob_part part;
    memcpy(&part, payload, sizeof part);
    if (part.index == 0) world.text_bytes = 0;
    if (part.bytes > sizeof world.text - world.text_bytes) return;
    world.text_stream = part.stream;
    memcpy(world.text + world.text_bytes, payload + sizeof part, part.bytes);
    world.text_bytes += part.bytes;
}

static void close_blob(const unsigned char *payload) {
    io_blob_close close;
    memcpy(&close, payload, sizeof close);
    if (close.starts != evhost_starts(&world.host) || close.stream != world.text_stream) return;
    io_blob_stored stored = {.stream = close.stream, .bytes = world.text_bytes, .system = 1, .source = IO_SOURCE_PARTS, .outcome = IO_STORED_OK};
    keep_blob(world.text, world.text_bytes, stored.hash);
    add_job(0, ORDER_WORLD_BLOB_STORED, &stored, sizeof stored);
}

static uint32_t nibble(unsigned char digit) {
    return digit >= 'a' ? digit - 'a' + 10u : digit - (uint32_t)'0';
}

static bool read_order(core_str_t arguments, uint8_t digest[LANDING_DIGEST_BYTES], core_str_t *order) {
    if (arguments.len < LANDING_DIGEST_BYTES * 2) return false;
    for (uint32_t index = 0; index < LANDING_DIGEST_BYTES; index++) {
        digest[index] = testfit_u8(nibble((unsigned char)arguments.ptr[index * 2]) * 16u + nibble((unsigned char)arguments.ptr[index * 2 + 1]));
    }
    return find_blob(digest, order);
}

static void end_program(const proc_start_wanted *wanted, uint64_t request) {
    proc_output_stored printed = {.run_id = wanted->run_id, .length = program_end.output.length, .stream = PROC_STREAM_STDOUT};
    proc_exited ended = {.run_id = wanted->run_id, .request_seq = request, .wall_time_us = 1000, .exit_code = program_end.exit_code,
                         .stdout_chunks = printed.length == 0 ? 0 : 1, .term_kind = PROC_TERM_EXITED};
    proc_unknown lost = {.run_id = wanted->run_id, .request_seq = request, .reason = 1};
    if (program_end.lost) {
        add_job(program_end.after_s, ORDER_WORLD_UNKNOWN, &lost, sizeof lost);
        return;
    }
    keep_blob(program_end.output.bytes, printed.length, printed.hash);
    if (printed.length != 0) add_job(program_end.after_s, ORDER_WORLD_OUTPUT_STORED, &printed, sizeof printed);
    add_job(program_end.after_s, ORDER_WORLD_EXITED, &ended, sizeof ended);
}

static void start_program(const evhost_delivery *delivery) {
    proc_start_wanted wanted;
    uint8_t digest[LANDING_DIGEST_BYTES];
    memcpy(&wanted, delivery->payload, sizeof wanted);
    const char *text = (const char *)delivery->payload + sizeof wanted;
    order_world_started started = {.program = {text, wanted.program_bytes}, .digest = digest};
    core_str_t arguments = {text + wanted.program_bytes, wanted.args_bytes};
    if (wanted.starts != evhost_starts(&world.host)) return;
    memset(&program_end, 0, sizeof program_end);
    if (!read_order(arguments, digest, &started.order)) {
        world.refused++;
        program_end.lost = true;
    } else {
        world.port.ops->run(world.port.context, &started, &program_end);
    }
    end_program(&wanted, delivery->head.seq);
}

static void start_build(const evhost_delivery *delivery) {
    static order_world_asked asked;
    memcpy(&asked.event, delivery->payload, sizeof asked.event);
    asked.question = (core_str_t){(const char *)delivery->payload + sizeof asked.event, asked.event.question_bytes};
    landing_answer_came came = {.build = asked.event.build, .what = LANDING_CAME_ANSWER};
    if (world.port.ops->build == NULL || delivery->again) return;
    memset(&built, 0, sizeof built);
    world.port.ops->build(world.port.context, &asked, &built);
    if (built.silent) return;
    memcpy(came.key, asked.event.key, sizeof came.key);
    came.answer_bytes = built.answer.length;
    keep_blob(built.answer.bytes, built.answer.length, came.answer);
    add_job(built.after_s, ORDER_WORLD_ANSWER_CAME, &came, sizeof came);
}

static void take_wake(const unsigned char *payload) {
    clock_wake wake;
    memcpy(&wake, payload, sizeof wake);
    uint32_t due_s = world.now_s + wake.after_s;
    if (world.tick_s == 0 || due_s < world.tick_s) world.tick_s = due_s;
}

static uint64_t run_of(const world_job *job) {
    uint64_t run_id = 0;
    if (job->kind == ORDER_WORLD_OUTPUT_STORED || job->kind == ORDER_WORLD_EXITED || job->kind == ORDER_WORLD_UNKNOWN) {
        memcpy(&run_id, job->payload, sizeof run_id);
    }
    return run_id;
}

static void kill_program(const unsigned char *payload) {
    proc_kill_wanted wanted;
    uint32_t kept = 0;
    memcpy(&wanted, payload, sizeof wanted);
    for (uint32_t index = 0; index < world.job_count; index++) {
        if (run_of(&world.jobs[index]) == wanted.run_id) continue;
        world.jobs[kept] = world.jobs[index];
        kept++;
    }
    proc_killed ended = {.run_id = wanted.run_id, .request_seq = 1, .signal = 15, .reason = wanted.reason};
    if (kept == world.job_count) return;
    world.job_count = kept;
    add_job(1, ORDER_WORLD_KILLED, &ended, sizeof ended);
}

static void deliver_payload(uint16_t kind, const unsigned char *payload) {
    if (kind == ORDER_WORLD_BLOB_PART) take_part(payload);
    else if (kind == ORDER_WORLD_BLOB_CLOSE) close_blob(payload);
    else if (kind == ORDER_WORLD_CLOCK_WAKE) take_wake(payload);
    else if (kind == ORDER_WORLD_KILL_WANTED) kill_program(payload);
}

static bool deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    uint16_t kind = delivery->head.kind;
    (void)outlet;
    if (!order_notes_take(delivery)) world.refused++;
    if (kind == ORDER_WORLD_START_WANTED) start_program(delivery);
    else if (kind == ORDER_WORLD_ASKED) start_build(delivery);
    else deliver_payload(kind, delivery->payload);
    return true;
}

static evhost_config host_config(void) {
    return (evhost_config){
        .application = application, .files = files_with_room(), .file_name = core_str_from_cstr("events"), .lock = {&lock_ops, NULL},
        .lock_key = core_str_from_cstr("events.lock"), .wall = simclock_wall_port(&world.clock), .random = simrng_port(&world.random),
        .outlet = {NULL, deliver}, .guard = &world.guard,
        .tables = {plan_kinds, WORLD_PLAN, plan_refs, WORLD_PLAN, plan_instances, sizeof plan_instances / sizeof plan_instances[0]},
        .memory = {host_memory, sizeof host_memory}, .scratch = &scratch, .scratch_bytes = sizeof scratch, .group_bytes = WORLD_STEP + 1048576,
        .window_bytes = RAWFILE_MIN_WINDOW_BYTES, .block_bytes = 512, .group_steps = 1, .refusal_limit = 16,
        .reserve_bytes = (uint64_t)application->systems[0]->inbox_inputs * WORLD_STEP, .check_states = false,
    };
}

static bool settle(void) {
    evhost_ran ran;
    for (uint32_t turn = 0; turn < 10000; turn++) {
        evhost_rc code = evhost_run(&world.host, &ran);
        world.refused += ran.refused;
        if (code == EVHOST_IDLE) return true;
        if (code != EVHOST_OK) return false;
    }
    return false;
}

static bool open_host(void) {
    static evhost_config config;
    static evhost_report report;
    config = host_config();
    world.started_s = world.now_s;
    world.tick_s = 0;
    evhost_set_blobs(&world.host, blob_window, NULL);
    return evhost_open(&world.host, &config, &report) == EVHOST_OK && settle();
}

bool order_world_open(const order_world_port *port, const order_world_settings *settings) {
    memset(&world, 0, offsetof(world_state, arena));
    order_notes_clear();
    application = order_app(&settings->hands, &settings->order);
    world.port = *port;
    world.now_s = 1;
    testfit_sure(simfs_init(&world.files, (simfs_storage){file_room, sizeof file_room}, 4, WORLD_FILE));
    simclock_init(&world.clock, 1000);
    simclock_wall_set(&world.clock, WORLD_START_S, 0);
    simrng_seed(&world.random, 7);
    return open_host();
}

static bool same_as_before(void) {
    intake_before.wake_s = order_app_now()->intake.book.wake_s;
    order_before.wake_s = order_app_now()->order.book.wake_s;
    if (memcmp(&intake_before, &order_app_now()->intake.book, sizeof intake_before) != 0) return false;
    return memcmp(&order_before, &order_app_now()->order.book, sizeof order_before) == 0;
}

bool order_world_open_again(void) {
    uint32_t kept = 0;
    intake_before = order_app_now()->intake.book;
    order_before = order_app_now()->order.book;
    evhost_close(&world.host);
    world.lock_held = false;
    world.guard.poisoned = false;
    memset(&world.host, 0, sizeof world.host);
    for (uint32_t index = 0; index < world.job_count; index++) {
        if (world.jobs[index].kind != ORDER_WORLD_ANSWER_CAME) continue;
        world.jobs[kept] = world.jobs[index];
        kept++;
    }
    world.job_count = kept;
    return open_host() && same_as_before();
}

bool order_world_push(uint16_t kind, const void *payload, uint32_t bytes) {
    evhost_input input = {.kind = kind, .len = bytes, .payload = payload};
    if (evhost_push(&world.host, &input) != EVHOST_OK || !settle()) return false;
    world.pushes++;
    return world.pushes != world.restart_at || order_world_open_again();
}

void order_world_restart_at(uint32_t push) {
    world.restart_at = push;
}

uint32_t order_world_pushes(void) {
    return world.pushes;
}

static bool do_jobs(void) {
    uint32_t index = 0;
    while (index < world.job_count) {
        if (world.jobs[index].due_s > world.now_s) {
            index++;
            continue;
        }
        world_job job = world.jobs[index];
        world.job_count--;
        memmove(&world.jobs[index], &world.jobs[index + 1], (world.job_count - index) * sizeof world.jobs[0]);
        if (!order_world_push(job.kind, job.payload, job.bytes)) return false;
        index = 0;
    }
    return true;
}

static uint32_t next_s(uint32_t until_s) {
    uint32_t next = until_s;
    if (world.tick_s != 0 && world.tick_s < next) next = world.tick_s;
    for (uint32_t index = 0; index < world.job_count; index++) {
        if (world.jobs[index].due_s < next) next = world.jobs[index].due_s;
    }
    return next > world.now_s ? next : world.now_s;
}

bool order_world_pass(uint32_t seconds) {
    uint32_t until_s = world.now_s + seconds;
    while (true) {
        uint32_t next = next_s(until_s);
        simclock_advance(&world.clock, (uint64_t)(next - world.now_s) * 1000);
        world.now_s = next;
        if (!do_jobs()) return false;
        if (world.tick_s != 0 && world.tick_s <= world.now_s) {
            clock_tick tick = {.at_s = world.now_s - world.started_s};
            world.tick_s = 0;
            if (!order_world_push(ORDER_WORLD_CLOCK_TICK, &tick, sizeof tick)) return false;
            continue;
        }
        if (world.now_s >= until_s) return true;
    }
}

bool order_world_is_quiet(void) {
    return world.job_count == 0 && (world.tick_s == 0 || world.tick_s > world.now_s + INTAKE_WAIT_MOST_S);
}

uint32_t order_world_now_s(void) {
    return world.now_s;
}

const intake_book *order_world_intake(void) {
    return &order_app_now()->intake.book;
}

const hands_book *order_world_hands(void) {
    return &order_app_now()->hands.book;
}

const order_book *order_world_order(void) {
    return &order_app_now()->order.book;
}

uint32_t order_world_refused(void) {
    return world.refused;
}

bool order_world_first(uint32_t project, const uint8_t *commit, const uint8_t *tree) {
    landing_moved_outside event = {.landing = 1, .project = project, .line = LANDING_LINE_LATEST, .id_bytes = ORDER_WORLD_ID_BYTES,
                                   .tree_kind = LANDING_TREE_GIT};
    memcpy(event.commit, commit, sizeof event.commit);
    memcpy(event.tree, tree, sizeof event.tree);
    return order_world_push(ORDER_WORLD_MOVED_OUTSIDE, &event, sizeof event);
}

bool order_world_offer(uint32_t word, uint32_t project, const uint8_t *commit) {
    landing_brought event = {.item = {.seq = word, .cluster = 1, .epoch = 1}, .run = {.seq = 5000 + word, .cluster = 1, .epoch = 1},
                             .answer_to = 1, .word = word, .project = project, .person = 9, .word_kind = LANDING_WORD_ITEM,
                             .source = LANDING_SOURCE_HOOK, .id_bytes = ORDER_WORLD_ID_BYTES, .tree_kind = LANDING_TREE_GIT};
    memcpy(event.commit, commit, sizeof event.commit);
    return order_world_push(ORDER_WORLD_BROUGHT, &event, sizeof event);
}

bool order_world_agree(uint32_t change, uint64_t run) {
    const intake_change *row = intake_find(order_world_intake(), change);
    if (row == NULL) return false;
    landing_agreed event = {.run = {.seq = run, .cluster = 1, .epoch = 1}, .answer_to = 1, .change = change, .version = row->offer.version,
                            .kind = LANDING_AGREES_READ, .role = LANDING_ROLE_READER, .id_bytes = ORDER_WORLD_ID_BYTES};
    memcpy(event.commit, row->offer.commit, sizeof event.commit);
    return order_world_push(ORDER_WORLD_AGREED, &event, sizeof event);
}

bool order_world_wish(uint8_t what, uint8_t reason) {
    landing_wished event = {.answer_to = 1, .person = 4, .what = what, .reason = reason};
    return order_world_push(ORDER_WORLD_WISHED, &event, sizeof event);
}

bool order_world_take_out(uint32_t change) {
    const intake_change *row = intake_find(order_world_intake(), change);
    landing_wished event = {.answer_to = 2, .person = 4, .what = LANDING_WISH_OUT, .change = change};
    if (row == NULL) return true;
    event.version = row->offer.version;
    return order_world_push(ORDER_WORLD_WISHED, &event, sizeof event);
}
