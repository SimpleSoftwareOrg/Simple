#ifndef LIB_DRV_NODEKEEP_TESTS_NODEKEEP_WORLD_H
#define LIB_DRV_NODEKEEP_TESTS_NODEKEEP_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/nodekeep/nodekeep.h"
#include "lib/sim/boxsim/boxsim.h"
#include "lib/sim/machinesim/machinesim.h"

enum { WORLD_KEYS = 64, WORLD_CLUSTER = 3, WORLD_EPOCH = 1, WORLD_FILES = 140, WORLD_CONTENT = 32768, WORLD_STORAGE = 65536 };

typedef struct world_life {
    uint32_t begun;
    uint32_t over;
    uint32_t forgotten;
    bool leftover;
} world_life;

typedef struct world {
    _Alignas(16) uint8_t storage[WORLD_STORAGE];
    uint8_t bytes[ATTEMPTFILE_CLOSED_BYTES];
    attemptfile_closed closed;
    machinesim machine;
    boxsim boxes;
    world_life lives[WORLD_KEYS];
    attemptfile_key stranger;
    uint64_t late_seq;
    uint64_t held_stop;
    uint32_t start_ms;
    uint32_t run_ms;
    uint32_t starts;
    uint32_t stops;
    bool endless;
    bool holds_stops;
    bool refuses_start;
    bool refuses_forget;
    bool keeps_disk;
    bool node_killed;
    bool forgot_without_end;
    bool counts_too_many;
} world;

__attribute__((warn_unused_result)) bool world_open(world *place);
__attribute__((warn_unused_result)) bool world_box_start(void *context, const attemptfile_spec *spec);
void world_box_stop(void *context, const attemptfile_key *key);
__attribute__((warn_unused_result)) nodekeep_box world_box_state(void *context, const attemptfile_key *key);
__attribute__((warn_unused_result)) uint32_t world_box_list(void *context, attemptfile_key *keys, uint32_t capacity);
__attribute__((warn_unused_result)) bool world_box_forget(void *context, const attemptfile_key *key);
__attribute__((warn_unused_result)) nodekeep_boxes world_port(world *place);
__attribute__((warn_unused_result)) bool world_reboot(world *place);
__attribute__((warn_unused_result)) bool world_revive(world *place);
void world_advance(world *place, uint64_t milliseconds);
void world_let_stop(world *place);
__attribute__((warn_unused_result)) bool world_appear(world *place, uint64_t seq);
__attribute__((warn_unused_result)) attemptfile_key world_key(uint64_t seq);

__attribute__((warn_unused_result)) bool world_holds(world *place, uint64_t seq, attemptfile_kind kind);
__attribute__((warn_unused_result)) bool world_erase(world *place, uint64_t seq, attemptfile_kind kind);
__attribute__((warn_unused_result)) bool world_is_closed(world *place, uint64_t seq);
__attribute__((warn_unused_result)) bool world_write_spec(world *place, uint64_t seq);
__attribute__((warn_unused_result)) bool world_write_started(world *place, uint64_t seq, uint64_t boot);
__attribute__((warn_unused_result)) bool world_write_end(world *place, uint64_t seq, uint32_t cause, int32_t code);
__attribute__((warn_unused_result)) bool world_write_closed(world *place, uint64_t seq);
__attribute__((warn_unused_result)) bool world_write_under(world *place, uint64_t seq, attemptfile_kind kind, uint64_t name_seq);
__attribute__((warn_unused_result)) bool world_write_text(world *place, const char *name, const char *text);
__attribute__((warn_unused_result)) bool world_holds_text(world *place, const char *name, const char *text);

#endif
