#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhandback/tests/evhandback_kit.h"
#include "lib/sim/testfit/testfit.h"

simfs_t evhandback_kit_fs;
simclock_t evhandback_kit_clock;
simrng_t evhandback_kit_rng;
rawfile_guard evhandback_kit_guard;
evhandback_kit_peer evhandback_kit_new;
evhandback_kit_peer evhandback_kit_old;
evhandback_answers evhandback_kit_answers;
evhandback_report evhandback_kit_report;
evhost_report evhandback_kit_seed_report;
_Alignas(8) unsigned char evhandback_kit_buffer[EVHANDBACK_MIN_BUFFER_BYTES];

enum { HB_KIT_KINDS = 64, HB_KIT_REFS = 64, HB_KIT_INSTANCES = 8 };

typedef struct hb_tables {
    evplan_kind kinds[HB_KIT_KINDS];
    evplan_ref refs[HB_KIT_REFS];
    evplan_instance instances[HB_KIT_INSTANCES];
} hb_tables;

typedef struct hb_host_setup {
    const ev_application *application;
    core_str_t name;
    bool *locked;
    unsigned char *memory;
    size_t memory_bytes;
    uint32_t group_bytes;
    bool ask_may_wait;
    hb_tables *tables;
} hb_host_setup;

static const char SOURCE_NAME[] = "source";
static const char WORK_NAME[] = "work";
static const evhost_wait_kind ASK_WAITS[] = {{.system = HB_SYSTEM, .kind = HB_ASK_KIND}};
static _Alignas(16) unsigned char g_disk[HB_KIT_DISK_BYTES];
static _Alignas(8) unsigned char g_scratch[EVHANDBACK_MIN_BUFFER_BYTES];
static evhost g_seed_host;
static evhost_config g_tmp_config;
static evhost_report g_tmp_report;
static _Alignas(8) unsigned char g_seed_memory[HB_KIT_HOST_MEMORY];
static hb_tables g_seed_tables;
static hb_tables g_new_tables;
static hb_tables g_old_tables;
static bool g_seed_locked;

core_str_t evhandback_kit_source_name(void) {
    return (core_str_t){.ptr = SOURCE_NAME, .len = sizeof SOURCE_NAME - 1u};
}

core_str_t evhandback_kit_work_name(void) {
    return (core_str_t){.ptr = WORK_NAME, .len = sizeof WORK_NAME - 1u};
}

static ports_lock_err_t fake_acquire(void *context, core_str_t key, uint64_t deadline) {
    bool *locked = context;
    (void)key;
    (void)deadline;
    if (*locked) return PORTS_LOCK_E_BUSY;
    *locked = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t fake_release(void *context) {
    bool *locked = context;
    *locked = false;
    return PORTS_LOCK_OK;
}

static bool fake_held(void *context) {
    const bool *locked = context;
    return *locked;
}

static const ports_lock_ops_t FAKE_LOCK_OPS = {
    .acquire = fake_acquire, .release = fake_release, .held = fake_held,
};

static bool fake_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    (void)outlet;
    (void)delivery;
    return true;
}

static void fill_host_ports(evhost_config *config, const hb_host_setup *setup) {
    config->files = simfs_port(&evhandback_kit_fs);
    config->file_name = setup->name;
    config->lock = (ports_lock_t){.ops = &FAKE_LOCK_OPS, .ctx = setup->locked};
    config->lock_key = setup->name;
    config->wall = simclock_wall_port(&evhandback_kit_clock);
    config->random = simrng_port(&evhandback_kit_rng);
    config->outlet = (evhost_outlet){.context = NULL, .deliver = fake_deliver};
    config->guard = &evhandback_kit_guard;
}

static void fill_host_config(evhost_config *config, const hb_host_setup *setup) {
    memset(config, 0, sizeof *config);
    config->application = setup->application;
    fill_host_ports(config, setup);
    config->tables = (evplan_tables){.kinds = setup->tables->kinds, .kind_cap = HB_KIT_KINDS,
                                     .refs = setup->tables->refs, .ref_cap = HB_KIT_REFS,
                                     .instances = setup->tables->instances, .instance_cap = HB_KIT_INSTANCES};
    config->memory = (evhost_memory){.bytes = setup->memory, .size = setup->memory_bytes};
    config->group_bytes = setup->group_bytes > 0 ? setup->group_bytes : HB_KIT_GROUP_BYTES;
    config->window_bytes = HB_KIT_WINDOW_BYTES;
    config->block_bytes = HB_KIT_BLOCK_BYTES;
    config->group_steps = 8;
    config->refusal_limit = 4;
    if (setup->ask_may_wait) {
        config->wait_kinds = ASK_WAITS;
        config->wait_kind_count = 1;
    }
    config->reserve_bytes = evhost_drain_bytes(config);
}

static void reset_peer(evhandback_kit_peer *peer, const ev_application *application) {
    memset(peer, 0, sizeof *peer);
    peer->application = application;
}

bool evhandback_kit_reset(void) {
    bool mounted = simfs_init(&evhandback_kit_fs, (simfs_storage){g_disk, sizeof g_disk}, HB_KIT_FILES, HB_KIT_DATA_CAP);
    simclock_init(&evhandback_kit_clock, 1);
    simclock_wall_set(&evhandback_kit_clock, 1700000000, 0);
    simrng_seed(&evhandback_kit_rng, 12345);
    evhandback_kit_guard.poisoned = false;
    g_seed_locked = false;
    evhandback_app_reset();
    reset_peer(&evhandback_kit_new, evhandback_app_new());
    reset_peer(&evhandback_kit_old, evhandback_app_old());
    memset(&evhandback_kit_answers, 0, sizeof evhandback_kit_answers);
    memset(&evhandback_kit_report, 0, sizeof evhandback_kit_report);
    memset(evhandback_kit_buffer, 0, sizeof evhandback_kit_buffer);
    return mounted;
}

static void fill_open_result(evhandback_open_result *out, const evhost_report *report) {
    out->result = report->result;
    out->skipped_kinds = report->skipped_kinds;
    out->skipped_kind_count = report->skipped_kind_count;
    out->more_skipped_kinds = report->more_skipped_kinds;
    out->skipped = report->skipped;
    out->future_systems = report->future_systems;
    out->ahead_catalogs = report->ahead_catalogs;
    out->system = report->system;
    out->seq = report->seq;
    out->offset = report->offset;
}

static evhost_rc open_peer_host(evhandback_kit_peer *peer, const evhandback_open_args *args,
                                 evhandback_open_result *out) {
    hb_tables *tables = peer == &evhandback_kit_new ? &g_new_tables : &g_old_tables;
    hb_host_setup setup = {.application = peer->application, .name = args->file_name, .locked = &peer->locked,
                           .memory = peer->memory, .memory_bytes = sizeof peer->memory,
                           .group_bytes = peer->group_bytes, .ask_may_wait = peer->ask_may_wait,
                           .tables = tables};
    evhost_rc result;
    fill_host_config(&g_tmp_config, &setup);
    g_tmp_config.skip_rule = args->skip_rule;
    g_tmp_config.skip_kinds = args->skip_kinds;
    g_tmp_config.skip_kind_count = args->skip_kind_count;
    memset(&g_tmp_report, 0, sizeof g_tmp_report);
    result = evhost_open(&peer->host, &g_tmp_config, &g_tmp_report);
    fill_open_result(out, &g_tmp_report);
    return result;
}

static evhost_rc peer_open(void *context, const evhandback_open_args *args, evhandback_open_result *out) {
    evhandback_kit_peer *peer = context;
    peer->open_calls++;
    peer->last_skip_rule = args->skip_rule;
    peer->last_skip_count = args->skip_kind_count;
    peer->work_files = args->files;
    peer->work_name = args->file_name;
    if (peer->force_open != EVHOST_OK) {
        out->result = peer->force_open;
        return peer->force_open;
    }
    return open_peer_host(peer, args, out);
}

static evhost_rc peer_push(void *context, const evhost_input *input) {
    evhandback_kit_peer *peer = context;
    evhandback_ask ask;
    peer->push_calls++;
    if (input->len == sizeof ask && peer->last_pushed_count < 16) {
        uint32_t slot = peer->last_pushed_count;
        memcpy(&ask, input->payload, sizeof ask);
        peer->last_pushed_values[slot] = ask.value;
        peer->last_pushed_count = slot + 1u;
    }
    if (peer->force_push != EVHOST_OK) return peer->force_push;
    return evhost_push(&peer->host, input);
}

static evhost_rc run_past_wait(evhandback_kit_peer *peer, evhost_ran *ran) {
    evhost_rc result = evhost_run(&peer->host, ran);
    if (result != EVHOST_IDLE || peer->passes_idle_on) return result;
    simclock_advance(&evhandback_kit_clock, EVHOST_WAIT_MS);
    return evhost_run(&peer->host, ran);
}

static bool made_up_run(evhandback_kit_peer *peer, evhost_ran *ran) {
    if (peer->force_run_forever) {
        ran->steps = peer->steps_of_forced_runs;
        return true;
    }
    if (peer->searching_runs > 0) {
        peer->searching_runs--;
        return true;
    }
    if (peer->leftover_runs == 0) return false;
    peer->leftover_runs--;
    ran->steps = 1;
    return true;
}

static evhost_rc peer_run(void *context, evhost_ran *ran) {
    evhandback_kit_peer *peer = context;
    evhost_rc result;
    peer->run_calls++;
    if (!peer->force_run_forever && peer->force_run != EVHOST_OK) return peer->force_run;
    if (made_up_run(peer, ran)) return EVHOST_OK;
    result = run_past_wait(peer, ran);
    if (peer->hides_steps) ran->steps = 0;
    return result;
}

static bool answer_from_state(evhandback_kit_peer *peer, const evhandback_desk_state *state,
                              uint16_t question, evhandback_answer *answer) {
    answer->bytes = 0;
    if (question == HB_KIT_Q_LAST) answer->value = state->last_value;
    else if (question == HB_KIT_Q_ASKS) answer->value = state->asks;
    else if (question == HB_KIT_Q_STARTS) answer->value = state->starts;
    else return false;
    if (peer->answer_offset_enabled) answer->value += peer->answer_offset;
    return true;
}

static bool peer_look(void *context, uint16_t question, evhandback_answer *answer) {
    evhandback_kit_peer *peer = context;
    uint16_t selector = evhost_selector(&peer->host, HB_SYSTEM, "desk.state");
    uint32_t bytes = 0;
    const evhandback_desk_state *state = evhost_state(&peer->host, HB_SYSTEM, selector, &bytes);
    peer->look_calls++;
    if (peer->force_look_fail) return false;
    if (peer->force_look_oversize) {
        answer->bytes = EVHANDBACK_ANSWER_BYTES + 1u;
        return true;
    }
    if (state == NULL || bytes != sizeof *state) return false;
    return answer_from_state(peer, state, question, answer);
}

static uint64_t scan_next_seq(const rawfile *file) {
    uint64_t next = 1;
    rawfile_cursor cursor;
    rawfile_record record;
    if (!rawfile_cursor_init(&cursor, g_scratch, sizeof g_scratch, RAWFILE_HEADER_BYTES)) return 1;
    while (rawfile_next(file, &cursor, &record) == RAWFILE_OK) {
        bool stepped = record.type == RAWFILE_EVENT || record.type == RAWFILE_RECEIVED;
        if (stepped && record.head.seq >= next) next = record.head.seq + 1u;
    }
    return next;
}

static bool ignore_visit(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

uint64_t evhandback_kit_next_seq(core_str_t name) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    rawfile_opened opened;
    uint64_t next = 1;
    rawfile_open_args args = {.files = simfs_port(&evhandback_kit_fs), .name = name, .guard = &guard,
                              .read_only = true, .buffer = g_scratch, .buffer_bytes = sizeof g_scratch,
                              .visit = ignore_visit};
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK) return 1;
    next = scan_next_seq(&file);
    rawfile_close(&file);
    return next;
}

static void peer_close(void *context) {
    evhandback_kit_peer *peer = context;
    peer->close_calls++;
    evhost_close(&peer->host);
    if (!peer->write_refusal_on_close) return;
    uint64_t seq = evhandback_kit_next_seq(peer->work_name);
    for (uint32_t index = 0; index < peer->refusal_count; index++) {
        testfit_sure(evhandback_kit_append_refusal(peer->work_name, peer->refusal_reason, seq + index));
    }
}

evhandback_program evhandback_kit_program(evhandback_kit_peer *peer, uint16_t max_reason) {
    return (evhandback_program){
        .context = peer, .max_reason = max_reason, .open = peer_open,
        .push = peer_push, .run = peer_run, .look = peer_look, .close = peer_close,
    };
}

evhandback_config evhandback_kit_config(const evhandback_program *new_prog, const evhandback_program *old_prog,
                                        const evhost_input *inputs, uint32_t input_count) {
    return (evhandback_config){
        .new_program = new_prog, .old_program = old_prog,
        .source_files = simfs_port(&evhandback_kit_fs), .source_name = evhandback_kit_source_name(),
        .work_files = simfs_port(&evhandback_kit_fs), .work_name = evhandback_kit_work_name(),
        .buffer = evhandback_kit_buffer, .buffer_bytes = sizeof evhandback_kit_buffer,
        .inputs = inputs, .input_count = input_count, .min_inputs = 1, .again_count = 0,
        .min_source_records = 1,
    };
}

static bool seed_push_and_run(uint64_t value) {
    evhost_ran ran;
    evhandback_ask ask = {.value = value};
    evhost_input input = {.system = HB_SYSTEM, .kind = HB_ASK_KIND, .len = sizeof ask, .payload = &ask};
    if (evhost_push(&g_seed_host, &input) != EVHOST_OK) return false;
    while (evhost_run(&g_seed_host, &ran) == EVHOST_OK) {
    }
    return true;
}

bool evhandback_kit_seed_source(uint32_t ask_count) {
    hb_host_setup setup = {.application = evhandback_app_old(), .name = evhandback_kit_source_name(),
                           .locked = &g_seed_locked, .memory = g_seed_memory,
                           .memory_bytes = sizeof g_seed_memory, .tables = &g_seed_tables};
    fill_host_config(&g_tmp_config, &setup);
    memset(&evhandback_kit_seed_report, 0, sizeof evhandback_kit_seed_report);
    if (evhost_open(&g_seed_host, &g_tmp_config, &evhandback_kit_seed_report) != EVHOST_OK) return false;
    for (uint32_t index = 0; index < ask_count; index++) {
        if (!seed_push_and_run((uint64_t)(index + 1u))) {
            evhost_close(&g_seed_host);
            return false;
        }
    }
    evhost_close(&g_seed_host);
    return true;
}

static uint32_t build_raw_event(uint16_t kind, uint64_t seq, ev_bytes payload) {
    rawfile_event event = {.system = HB_SYSTEM + 1u, .origin = NULL,
                           .head = {.len = payload.len, .kind = kind, .seq = seq, .time_us = 1}};
    uint32_t size;
    memset(g_scratch, 0, sizeof g_scratch);
    size = rawfile_put_event(g_scratch, sizeof g_scratch, &event);
    if (size == 0) return 0;
    if (payload.len > 0) memcpy(g_scratch + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, payload.bytes, payload.len);
    return rawfile_seal(g_scratch, size) ? size : 0;
}

static bool append_raw_record(core_str_t name, uint16_t kind, uint64_t seq, ev_bytes payload) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    rawfile_opened opened;
    rawfile_open_args args = {.files = simfs_port(&evhandback_kit_fs), .random = simrng_port(&evhandback_kit_rng),
                              .name = name, .guard = &guard, .group_max = HB_KIT_GROUP_BYTES,
                              .buffer = g_scratch, .buffer_bytes = sizeof g_scratch, .visit = ignore_visit};
    uint32_t size;
    rawfile_rc result;
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK) return false;
    size = build_raw_event(kind, seq, payload);
    result = size == 0 ? RAWFILE_ARG : rawfile_commit(&file, g_scratch, size, sizeof g_scratch);
    rawfile_close(&file);
    return result == RAWFILE_OK;
}

bool evhandback_kit_append_refusal(core_str_t name, uint16_t reason, uint64_t seq) {
    ev_step_refused refused;
    unsigned char bytes[sizeof refused];
    ev_bytes payload = {.bytes = bytes, .len = sizeof bytes};
    memset(&refused, 0, sizeof refused);
    refused.at_seq = seq;
    refused.reason = reason;
    memcpy(bytes, &refused, sizeof refused);
    return append_raw_record(name, EV_KIND_STEP_REFUSED, seq, payload);
}

bool evhandback_kit_append_bad_refusal(core_str_t name, uint32_t len, uint64_t seq) {
    unsigned char bytes[sizeof(ev_step_refused)];
    ev_bytes payload = {.bytes = bytes, .len = len};
    memset(bytes, 0, sizeof bytes);
    return append_raw_record(name, EV_KIND_STEP_REFUSED, seq, payload);
}
