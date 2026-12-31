#ifndef LIB_SIM_BOXSIM_BOXSIM_H
#define LIB_SIM_BOXSIM_BOXSIM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/machinesim/machinesim.h"

#define BOXSIM_NEVER UINT64_MAX
static const uint64_t BOXSIM_WORK_MOST = 1000000000000u;

enum { BOXSIM_BOXES = 40, BOXSIM_STEPS = 4, BOXSIM_START_MOST_MS = 180000 };

typedef enum { BOXSIM_OK = 0, BOXSIM_E_NAME, BOXSIM_E_SCRIPT, BOXSIM_E_ROOM } boxsim_rc;
typedef enum { BOXSIM_GONE = 0, BOXSIM_STARTING, BOXSIM_RUNNING } boxsim_state;
typedef enum { BOXSIM_EXIT, BOXSIM_WALL, BOXSIM_STOPPED, BOXSIM_MEMORY, BOXSIM_DISK } boxsim_cause;
typedef enum { BOXSIM_CPU, BOXSIM_DISK_OPS, BOXSIM_NETWORK, BOXSIM_SHARED } boxsim_shared;

typedef struct boxsim_step {
    uint64_t work[BOXSIM_SHARED];
    uint32_t most[BOXSIM_SHARED];
    uint64_t memory_bytes;
    uint64_t disk_bytes;
} boxsim_step;

typedef struct boxsim_script {
    boxsim_step steps[BOXSIM_STEPS];
    uint32_t step_count;
    uint32_t start_ms;
    uint32_t code;
    bool endless;
    uint64_t digest;
} boxsim_script;

typedef struct boxsim_limits {
    uint64_t memory_bytes;
    uint64_t disk_bytes;
    uint64_t wall_ms;
} boxsim_limits;

typedef struct boxsim_end {
    boxsim_cause cause;
    uint32_t code;
    uint64_t digest;
    uint64_t cpu_ms;
    uint64_t memory_bytes;
} boxsim_end;

typedef struct boxsim_hooks_ops {
    bool (*started)(void *ctx, uint64_t name);
    void (*ended)(void *ctx, uint64_t name, const boxsim_end *end);
} boxsim_hooks_ops;

typedef struct boxsim_hooks {
    void *ctx;
    const boxsim_hooks_ops *ops;
} boxsim_hooks;

typedef struct boxsim_box {
    uint64_t name;
    boxsim_script script;
    boxsim_limits limits;
    uint64_t due_ms;
    uint64_t left[BOXSIM_SHARED];
    uint64_t cpu_used;
    uint64_t memory_peak;
    uint32_t step;
    boxsim_state state;
} boxsim_box;

typedef struct boxsim {
    uint64_t capacity[BOXSIM_SHARED];
    uint64_t scale[BOXSIM_SHARED];
    boxsim_hooks hooks;
    uint64_t now_ms;
    boxsim_box boxes[BOXSIM_BOXES];
} boxsim;

__attribute__((warn_unused_result)) bool boxsim_init(boxsim *boxes, const machinesim_profile *profile, const boxsim_hooks *hooks, uint64_t now_ms);
__attribute__((warn_unused_result)) boxsim_rc boxsim_start(boxsim *boxes, uint64_t name, const boxsim_limits *limits, const boxsim_script *script);
__attribute__((warn_unused_result)) bool boxsim_stop(boxsim *boxes, uint64_t name);
void boxsim_crash(boxsim *boxes);
void boxsim_advance(boxsim *boxes, uint64_t now_ms);
__attribute__((warn_unused_result)) uint64_t boxsim_next_ms(const boxsim *boxes);
__attribute__((warn_unused_result)) boxsim_state boxsim_state_of(const boxsim *boxes, uint64_t name);
__attribute__((warn_unused_result)) uint32_t boxsim_list(const boxsim *boxes, uint64_t *names, uint32_t capacity);

#endif
