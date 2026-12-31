#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/sim/appjudge/src/appjudge_internal.h"

typedef struct seat {
    const ev_selector *selector;
    const unsigned char *bytes;
    uint32_t index;
    uint32_t system;
} seat;

typedef struct sweep sweep;

typedef enum {
    SWEEP_NONE = 0,
    SWEEP_DIGEST_KEEP,
    SWEEP_DIGEST_COMPARE,
    SWEEP_NAME_HIDE,
    SWEEP_FOLD_TOUCH,
    SWEEP_PART_LOOK,
    SWEEP_KINDS
} sweep_kind;

typedef void (*seat_fn)(sweep *run, const seat *place);

struct sweep {
    sweep_kind kind;
    uint64_t *kept;
    const uint64_t *digests;
    appjudge *judge;
    const ev_entry *entry;
    appjudge_place *found;
    core_str_t name;
    const char *moved;
    uint32_t count;
    uint32_t system;
};

static const uint64_t DIGEST_START = 14695981039346656037ull;
static const uint64_t DIGEST_PRIME = 1099511628211ull;

uint64_t appjudge_digest(const void *bytes, uint64_t count) {
    const unsigned char *cursor = bytes;
    uint64_t digest = DIGEST_START;
    for (uint64_t index = 0; index < count; index++) digest = (digest ^ cursor[index]) * DIGEST_PRIME;
    return digest;
}

static void digest_keep(sweep *run, const seat *place);
static void digest_compare(sweep *run, const seat *place);
static void name_hide(sweep *run, const seat *place);
static void fold_touch(sweep *run, const seat *place);
static void part_look(sweep *run, const seat *place);

static const seat_fn sweep_actions[SWEEP_KINDS] = {
    [SWEEP_NONE] = NULL,
    [SWEEP_DIGEST_KEEP] = digest_keep,
    [SWEEP_DIGEST_COMPARE] = digest_compare,
    [SWEEP_NAME_HIDE] = name_hide,
    [SWEEP_FOLD_TOUCH] = fold_touch,
    [SWEEP_PART_LOOK] = part_look,
};

static void instance_sweep(sweep *run, const ev_instance *instance) {
    const ev_module *module = instance->module;
    const unsigned char *state = instance->state;
    const sweep_kind kind = run->kind;
    if (module == NULL) return;
    if (kind == SWEEP_NONE) {
        run->count += module->selector_count;
        return;
    }
    for (uint16_t number = 0; number < module->selector_count; number++) {
        const ev_selector *selector = &module->selectors[number];
        const seat place = {.selector = selector, .bytes = state == NULL ? NULL : state + selector->offset,
                            .index = run->count, .system = run->system};
        run->count++;
        sweep_actions[kind](run, &place);
    }
}

static void system_sweep(sweep *run, const ev_system *system) {
    for (uint16_t index = 0; index < system->subsystem_count; index++) {
        const ev_subsystem *subsystem = &system->subsystems[index];
        for (uint16_t number = 0; number < subsystem->instance_count; number++) {
            instance_sweep(run, &subsystem->instances[number]);
        }
    }
    for (uint16_t index = 0; index < system->shared_count; index++) instance_sweep(run, &system->shared[index]);
}

static void states_sweep(sweep *run, const ev_application *application) {
    for (uint16_t index = 0; index < application->system_count; index++) {
        run->system = index;
        system_sweep(run, application->systems[index]);
    }
}

bool appjudge_states_fit(const ev_application *application) {
    sweep run = {.kind = SWEEP_NONE};
    states_sweep(&run, application);
    return run.count <= APPJUDGE_SELECTORS;
}

static void digest_keep(sweep *run, const seat *place) {
    if (place->bytes != NULL) run->kept[place->index] = appjudge_digest(place->bytes, place->selector->bytes);
}

void appjudge_states_keep(const ev_application *application, uint64_t *digests) {
    sweep run = {.kind = SWEEP_DIGEST_KEEP, .kept = digests};
    states_sweep(&run, application);
}

static void digest_compare(sweep *run, const seat *place) {
    if (run->found->what != NULL || place->bytes == NULL) return;
    if (run->digests[place->index] == appjudge_digest(place->bytes, place->selector->bytes)) return;
    run->found->what = place->selector->name;
    run->found->system = place->system;
}

bool appjudge_states_differ(const ev_application *application, const uint64_t *digests, appjudge_place *found) {
    sweep run = {.kind = SWEEP_DIGEST_COMPARE, .digests = digests, .found = found};
    states_sweep(&run, application);
    return found->what != NULL;
}

static void name_hide(sweep *run, const seat *place) {
    if (!core_str_eq(core_str_from_cstr(place->selector->name), run->name)) return;
    run->judge->unseen[place->index] = true;
    run->moved = place->selector->name;
}

bool appjudge_states_hide(appjudge *judge, core_str_t name) {
    sweep run = {.kind = SWEEP_NAME_HIDE, .judge = judge, .name = name};
    states_sweep(&run, judge->application);
    return run.moved != NULL;
}

void appjudge_states_note(appjudge *judge) {
    appjudge_states_keep(judge->application, judge->noted);
    memset(judge->marks, 0, sizeof judge->marks);
    judge->visitors = 0;
}

static void mark_put(appjudge *judge, uint32_t index) {
    uint32_t marks = judge->marks[index];
    if (judge->origin == APPJUDGE_BY_OTHER && (marks & APPJUDGE_BY_OTHER) != 0) marks |= APPJUDGE_BY_OTHERS;
    marks |= judge->origin;
    judge->marks[index] = core_at_most_u8(marks, UINT8_MAX);
}

static void fold_touch(sweep *run, const seat *place) {
    for (uint16_t index = 0; index < place->selector->fold_count; index++) {
        if (run->entry == NULL || place->selector->folds[index].entry == run->entry) mark_put(run->judge, place->index);
    }
}

void appjudge_states_touch(appjudge *judge, uint16_t system, const ev_entry *entry) {
    sweep run = {.judge = judge, .entry = entry};
    for (uint16_t index = 0; index < judge->application->system_count; index++) {
        run.kind = index == system ? SWEEP_FOLD_TOUCH : SWEEP_NONE;
        system_sweep(&run, judge->application->systems[index]);
    }
}

static bool there_and_back(const appjudge *judge, uint32_t marks) {
    if ((marks & APPJUDGE_BY_OTHERS) != 0) return true;
    return (marks & APPJUDGE_BY_VISITOR) != 0 && ((marks & APPJUDGE_BY_OTHER) != 0 || judge->visitors > 1);
}

static void part_look(sweep *run, const seat *place) {
    appjudge_note *note = &run->judge->note;
    uint32_t marks = run->judge->marks[place->index];
    bool same;
    if (place->bytes == NULL || run->judge->unseen[place->index]) return;
    same = run->judge->noted[place->index] == appjudge_digest(place->bytes, place->selector->bytes);
    if (!same && marks == 0 && note->lost.what == NULL) {
        note->lost.what = place->selector->name;
        note->lost.system = place->system;
    }
    if (note->why == NULL && (same ? there_and_back(run->judge, marks) : marks != 0)) note->why = place->selector->name;
}

void appjudge_states_look(appjudge *judge) {
    sweep run = {.kind = SWEEP_PART_LOOK, .judge = judge};
    states_sweep(&run, judge->application);
}
