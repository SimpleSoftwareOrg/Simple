#ifndef LIB_SIM_FLEETSIM_FLEETSIM_H
#define LIB_SIM_FLEETSIM_FLEETSIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/nodehealth/nodehealth.h"
#include "lib/drv/nodekeep/nodekeep.h"
#include "lib/fmt/attemptfile/attemptfile.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/boxsim/boxsim.h"
#include "lib/sim/machinesim/machinesim.h"
#include "lib/sim/netsim/netsim.h"
#include "lib/sim/simrng/simrng.h"

enum { FLEETSIM_HOSTS = NETSIM_HOSTS, FLEETSIM_HEAD = 0, FLEETSIM_TURN_MS = 1000, FLEETSIM_BEAT_MS = 2000 };

enum { FLEETSIM_FAULTS = 32, FLEETSIM_STALL_LEAST_MS = 1000, FLEETSIM_STALL_MOST_MS = 30000, FLEETSIM_DELAY_MOST_MS = 600000,
       FLEETSIM_STEPS_MOST = 1000000 };

enum { FLEETSIM_HEAD_FILES = 8, FLEETSIM_NODE_FILES = 140, FLEETSIM_NODE_CONTENT = 32768, FLEETSIM_NODE_DISK = 65536 };

typedef enum {
    FLEETSIM_SENT = 1, FLEETSIM_TAKEN, FLEETSIM_MISSED, FLEETSIM_BEGAN, FLEETSIM_ENDED,
    FLEETSIM_STORED, FLEETSIM_HEALTH, FLEETSIM_TURNED, FLEETSIM_OPENED, FLEETSIM_STOPPED, FLEETSIM_FAULTED
} fleetsim_what;

typedef enum {
    FLEETSIM_LINK_CUT = 1, FLEETSIM_LINK_LOSS, FLEETSIM_LINK_DOUBLING, FLEETSIM_LINK_DELAY, FLEETSIM_LINK_STALL,
    FLEETSIM_PROCESS_KILL, FLEETSIM_MACHINE_CRASH, FLEETSIM_MACHINE_STALL, FLEETSIM_WALL_JUMP, FLEETSIM_FAULT_KINDS
} fleetsim_fault_kind;

typedef struct fleetsim_fault {
    uint32_t at_ms;
    uint32_t lasts_ms;
    fleetsim_fault_kind kind;
    int32_t amount;
    uint16_t host;
    uint16_t other;
} fleetsim_fault;

typedef struct fleetsim_note {
    uint64_t world_ms;
    uint64_t number;
    const unsigned char *bytes;
    uint32_t len;
    uint16_t host;
    uint16_t kind;
    fleetsim_what what;
    bool again;
} fleetsim_note;

typedef struct fleetsim_caller {
    void *context;
    const boxsim_script *(*script)(void *context, const attemptfile_spec *spec);
    void (*watch)(void *context, const fleetsim_note *note);
} fleetsim_caller;

typedef struct fleetsim_kinds {
    uint16_t system;
    uint16_t job_wanted;
    uint16_t report;
    uint16_t refused;
    uint16_t node_changed;
    uint16_t want;
} fleetsim_kinds;

typedef struct fleetsim_setup {
    uint64_t seed;
    int64_t wall_sec;
    uint32_t hosts;
    uint32_t cluster;
    const machinesim_profile *profiles;
    netsim_link link;
    const fleetsim_fault *faults;
    uint32_t fault_count;
    fleetsim_caller caller;
    fleetsim_kinds kinds;
    evhost_config core;
    evhost_memory disk;
} fleetsim_setup;

typedef enum { FLEETSIM_WAITS = 0, FLEETSIM_ACTS, FLEETSIM_OVER } fleetsim_phase;

typedef enum { FLEETSIM_NOBODY = 0, FLEETSIM_PROGRAM, FLEETSIM_BOX } fleetsim_writer;

typedef struct fleetsim_row {
    fleetsim_fault fault;
    uint64_t steps_left;
    fleetsim_phase phase;
    bool struck;
} fleetsim_row;

typedef struct fleetsim_script {
    fleetsim_row rows[FLEETSIM_FAULTS];
    uint64_t steps_before;
    uint32_t count;
    fleetsim_writer writer;
    bool armed;
    bool down[FLEETSIM_HOSTS];
} fleetsim_script;

typedef struct fleetsim_head {
    evhost core;
    rawfile_guard guard;
    nodehealth health;
    simrng_t random;
    uint64_t turn_at_ms;
    uint64_t beat_at_ms;
    bool up;
} fleetsim_head;

typedef struct fleetsim fleetsim;

typedef struct fleetsim_node {
    _Alignas(16) uint8_t disk[FLEETSIM_NODE_DISK];
    fleetsim *fleet;
    nodekeep keep;
    boxsim boxes;
    uint64_t box_ms;
    uint64_t turn_at_ms;
    uint16_t host;
    bool up;
} fleetsim_node;

struct fleetsim {
    fleetsim_setup setup;
    uint64_t world_ms;
    uint64_t trace;
    uint32_t stops;
    uint32_t refused_sends;
    uint32_t lost_ends;
    uint8_t record[ATTEMPTFILE_END_BYTES];
    netsim_frame taken;
    netsim_frame sent;
    fleetsim_script script;
    fleetsim_head head;
    machinesim machines[FLEETSIM_HOSTS];
    fleetsim_node nodes[FLEETSIM_HOSTS];
    netsim net;
};

__attribute__((warn_unused_result)) bool fleetsim_init(fleetsim *fleet, const fleetsim_setup *setup);
__attribute__((warn_unused_result)) bool fleetsim_start(fleetsim *fleet, uint16_t host);
void fleetsim_kill(fleetsim *fleet, uint16_t host);
__attribute__((warn_unused_result)) uint64_t fleetsim_ask(fleetsim *fleet, const nodework_job_wanted *wanted);
__attribute__((warn_unused_result)) bool fleetsim_run_to(fleetsim *fleet, uint64_t world_ms);
__attribute__((warn_unused_result)) bool fleetsim_node_box_start(void *context, const attemptfile_spec *spec);
void fleetsim_node_box_stop(void *context, const attemptfile_key *key);
__attribute__((warn_unused_result)) nodekeep_box fleetsim_node_box_state(void *context, const attemptfile_key *key);
__attribute__((warn_unused_result)) uint32_t fleetsim_node_box_list(void *context, attemptfile_key *keys, uint32_t capacity);
__attribute__((warn_unused_result)) bool fleetsim_node_box_forget(void *context, const attemptfile_key *key);

#endif
