#include <string.h>

#include "lib/rt/evrehearse/tests/rehearse_kit.h"

enum { ROOM_VIEW = 1024, ROOM_KINDS = 64, ROOM_REFS = 64, ROOM_INSTANCES = 8, ROOM_SYSTEMS = 2 };

typedef struct room_plan {
    evplan_kind kinds[ROOM_KINDS];
    evplan_ref refs[ROOM_REFS];
    evplan_instance instances[ROOM_INSTANCES];
} room_plan;

typedef struct room {
    _Alignas(8) unsigned char truth[ROOM_VIEW];
    _Alignas(8) unsigned char trial[ROOM_VIEW];
    evdry dry;
    room_plan plans[2];
} room;

static room rooms[ROOM_SYSTEMS];
static evdry *const dries[ROOM_SYSTEMS] = {&rooms[0].dry, &rooms[1].dry};
static _Alignas(8) unsigned char memory[5 * KIT_SLOT_BYTES + 64];
static rehearse_done done;
static uint64_t ticks;

rehearse_done *rehearse_kit_done(void) {
    return &done;
}

static void *room_begin(void *context) {
    room *own = context;
    memcpy(own->trial, own->truth, sizeof own->trial);
    return own->trial;
}

static bool room_forget(void *context) {
    room *own = context;
    memset(own->trial, 0, sizeof own->trial);
    return true;
}

static evplan_tables room_tables(room_plan *plan) {
    return (evplan_tables){.kinds = plan->kinds, .kind_cap = ROOM_KINDS, .refs = plan->refs, .ref_cap = ROOM_REFS,
                           .instances = plan->instances, .instance_cap = ROOM_INSTANCES};
}

static const evdry_twin_ops room_twin_ops = {.begin = room_begin, .forget = room_forget};

static bool room_open(const ev_application *application, uint16_t system) {
    room *own = &rooms[system];
    evdry_report report;
    evdry_config config = {.system = application->systems[system],
                           .application = application,
                           .system_index = system,
                           .twin = {own->truth, sizeof own->truth, &room_twin_ops, own},
                           .true_tables = room_tables(&own->plans[0]),
                           .trial_tables = room_tables(&own->plans[1]),
                           .check_states = true,
                           .blobs = kit_blob_window,
                           .blob_context = kit_blob_bytes()};
    memset(own, 0, sizeof *own);
    return evdry_open(&own->dry, &config, &report) == EVDRY_OK;
}

static bool rehearse_judge(void *context, const evrehearse_step *step) {
    rehearse_seen *seen = context;
    if (seen->count < REHEARSE_SEEN) {
        seen->places[seen->count] = step->place;
        seen->stored_bytes[seen->count] = step->stored_bytes;
        seen->made_bytes[seen->count] = step->made_bytes;
    }
    seen->count++;
    return step->place.kind == seen->wanted_kind;
}

static uint64_t rehearse_clock(void *context) {
    uint64_t *now = context;
    *now += 1000;
    return *now;
}

static const evrehearse_judge_ops rehearse_judge_ops = {.judge = rehearse_judge};

evrehearse_config rehearse_kit_config(const ev_application *application) {
    memset(&done, 0, sizeof done);
    evreplay_kit_guard()->poisoned = false;
    return (evrehearse_config){.application = application, .systems = dries, .files = kit_port(), .file_name = evreplay_kit_name(),
                               .guard = evreplay_kit_guard(), .memory = memory, .memory_bytes = sizeof memory, .rows = done.rows,
                               .judge = &rehearse_judge_ops, .judge_context = &done.seen, .now_ns = rehearse_clock, .clock_context = &ticks,
                               .row_cap = REHEARSE_ROWS, .group_bytes = KIT_GROUP_BYTES};
}

evrehearse_rc rehearse_kit_run(const evrehearse_config *config) {
    for (uint16_t system = 0; system < ROOM_SYSTEMS; system++) {
        if (!room_open(config->application, system)) return EVREHEARSE_ARG;
    }
    return evrehearse_run(&done.run, config, &done.report);
}

evrehearse_rc rehearse_kit_app(const ev_application *application) {
    evrehearse_config config = rehearse_kit_config(application);
    return rehearse_kit_run(&config);
}

static bool silent_is(const evrehearse_silent *silent, const char *kind, const char *module) {
    if (strcmp(silent->kind, kind) != 0 || (module == NULL) != (silent->module == NULL)) return false;
    return module == NULL || strcmp(silent->module, module) == 0;
}

bool rehearse_kit_silent(uint16_t system, const char *kind, const char *module) {
    evrehearse_silent silent;
    for (uint32_t index = 0; evrehearse_never(&done.run, index, &silent); index++) {
        if (silent.system == system && silent_is(&silent, kind, module)) return true;
    }
    return false;
}

static bool bytes_hold(const void *place, size_t size, const unsigned char *needle, uint32_t bytes) {
    const unsigned char *look = place;
    for (size_t index = 0; index + bytes <= size; index++) {
        if (memcmp(look + index, needle, bytes) == 0) return true;
    }
    return false;
}

bool rehearse_kit_holds(const unsigned char *needle, uint32_t bytes) {
    return bytes_hold(&done, sizeof done, needle, bytes);
}
