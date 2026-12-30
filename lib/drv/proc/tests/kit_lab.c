#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/proc/tests/kit.h"
#include "lib/sim/testfit/testfit.h"

typedef struct kit_recipe {
    const char *program;
    const char *cwd;
    const char *cred;
    const char *args;
    uint32_t args_bytes;
    uint16_t arg_count;
    uint16_t reserved;
} kit_recipe;

static const kit_recipe kit_recipes[KIT_CHOICES] = {
    {"echo", "work/one", "", "", 0u, 0u, 0u},
    {"hang", "work/one", "", "5", 2u, 1u, 0u},
    {"stubborn", "work/one", "", "5", 2u, 1u, 0u},
    {"missing", "work/one", "", "", 0u, 0u, 0u},
    {"nope", "work/one", "", "", 0u, 0u, 0u},
    {"echo", "../up", "", "", 0u, 0u, 0u},
    {"echo", "work/one", "token", "", 0u, 0u, 0u},
    {"hang", "work/one", "", "x5", 3u, 1u, 0u},
    {"flood", "work/one", "", "", 0u, 0u, 0u},
    {"marker", "work/one", "", "", 0u, 0u, 0u},
    {"chatty", "work/one", "", "", 0u, 0u, 0u},
    {"escape", "work/one", "", "", 0u, 0u, 0u},
    {"sticky", "work/one", "", "", 0u, 0u, 0u},
    {"stuck", "work/one", "", "", 0u, 0u, 0u},
};

kit_lab_state kit_lab_mem;

static size_t kit_put(unsigned char *dest, size_t used, const void *bytes, size_t len) {
    memcpy(dest + used, bytes, len);
    return used + len;
}

static proc_start_wanted kit_fixed(const kit_ask *ask, const kit_recipe *recipe) {
    return (proc_start_wanted){.starts = ask->starts, .run_id = ask->run_id, .wall_limit_ms = ask->wall_limit_ms,
                               .arg_count = recipe->arg_count, .program_bytes = strlen(recipe->program) & UINT16_MAX,
                               .cwd_bytes = strlen(recipe->cwd) & UINT16_MAX,
                               .cred_ref_bytes = strlen(recipe->cred) & UINT16_MAX, .args_bytes = recipe->args_bytes,
                               .stream_mask = 3u};
}

static void kit_build(const kit_ask *ask, ev_out *out) {
    const kit_recipe *recipe = &kit_recipes[ask->choice % KIT_CHOICES];
    proc_start_wanted fixed = kit_fixed(ask, recipe);
    uint32_t len = PROC_START_WANTED_BYTES + fixed.program_bytes + fixed.cwd_bytes + fixed.cred_ref_bytes + fixed.args_bytes;
    unsigned char *dest = ev_reserve(out, KIT_OUT_START, len);
    if (dest == NULL) return;
    size_t used = kit_put(dest, 0u, &fixed, sizeof fixed);
    used = kit_put(dest, used, recipe->program, fixed.program_bytes);
    used = kit_put(dest, used, recipe->cwd, fixed.cwd_bytes);
    used = kit_put(dest, used, recipe->cred, fixed.cred_ref_bytes);
    testfit_sure(kit_put(dest, used, recipe->args, fixed.args_bytes) == len);
    ev_commit(out);
}

void kit_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    if (head->kind == KIT_ASK_START) {
        kit_ask ask;
        memcpy(&ask, payload, sizeof ask);
        kit_build(&ask, out);
        return;
    }
    void *dest = ev_reserve(out, KIT_OUT_KILL, head->len);
    if (dest == NULL) return;
    memcpy(dest, payload, head->len);
    ev_commit(out);
}

void kit_on_answer(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

void proc_kit_fold(void *state_ptr, const ev_head *head, const unsigned char *payload) {
    kit_lab_state *state = state_ptr;
    uint32_t slot = state->count < KIT_LOG_CAP ? state->count : KIT_LOG_CAP - 1u;
    kit_seen_event *seen = &state->events[slot];
    memset(seen, 0, sizeof *seen);
    seen->kind = head->kind;
    seen->len = head->len <= PROC_EXITED_BYTES ? head->len : PROC_EXITED_BYTES;
    memcpy(seen->payload, payload, seen->len);
    if (state->count < KIT_LOG_CAP) state->count++;
    state->total++;
}

const kit_lab_state *procd_kit_state(void) {
    return &kit_lab_mem;
}

void procd_kit_clear_lab(void) {
    memset(&kit_lab_mem, 0, sizeof kit_lab_mem);
}

static uint64_t kit_run_of(const kit_seen_event *seen) {
    uint64_t run_id = 0;
    size_t offset = seen->kind == KIT_IN_STARTED ? offsetof(proc_started, run_id) : 0u;
    memcpy(&run_id, seen->payload + offset, sizeof run_id);
    return run_id;
}

const kit_seen_event *procd_kit_find(uint16_t kind, uint64_t run_id) {
    for (uint32_t index = 0; index < kit_lab_mem.count; index++) {
        const kit_seen_event *seen = &kit_lab_mem.events[index];
        if (seen->kind == kind && kit_run_of(seen) == run_id) return seen;
    }
    return NULL;
}

bool procd_kit_copy(uint16_t kind, uint64_t run_id, void *out, size_t len) {
    const kit_seen_event *seen = procd_kit_find(kind, run_id);
    memset(out, 0, len);
    if (seen == NULL) return false;
    memcpy(out, seen->payload, len <= seen->len ? len : seen->len);
    return true;
}

uint32_t procd_kit_count(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < kit_lab_mem.count; index++) {
        count += kit_lab_mem.events[index].kind == kind ? 1u : 0u;
    }
    return count;
}

static bool kit_copy_pick(const kit_pick *pick, void *out, size_t len) {
    uint32_t seen_count = 0;
    memset(out, 0, len);
    for (uint32_t index = 0; index < kit_lab_mem.count; index++) {
        const kit_seen_event *seen = &kit_lab_mem.events[index];
        if (seen->kind != pick->kind || kit_run_of(seen) != pick->run_id) continue;
        if (seen_count == pick->nth) {
            memcpy(out, seen->payload, len <= seen->len ? len : seen->len);
            return true;
        }
        seen_count++;
    }
    return false;
}

bool procd_kit_output_nth(uint64_t run_id, uint32_t nth, proc_output_stored *out) {
    kit_pick pick = {.run_id = run_id, .nth = nth, .kind = KIT_IN_OUTPUT};
    return kit_copy_pick(&pick, out, sizeof *out);
}

bool procd_kit_unknown_nth(uint64_t run_id, uint32_t nth, proc_unknown *out) {
    kit_pick pick = {.run_id = run_id, .nth = nth, .kind = KIT_IN_UNKNOWN};
    return kit_copy_pick(&pick, out, sizeof *out);
}
