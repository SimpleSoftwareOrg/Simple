#ifndef LIB_DRV_ROOTPLAN_TESTS_WALK_H
#define LIB_DRV_ROOTPLAN_TESTS_WALK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootplan/rootplan.h"
#include "lib/sim/simfs/simfs.h"

enum { WALK_APPS = 3, WALK_NOBODY = 3, WALK_NUMBERS = 16, WALK_DISK_BYTES = 16384, WALK_STEPS_PER_WRITE = 4 };

typedef enum { WALK_RUNS = 0, WALK_ENDED_WELL, WALK_ENDED_BADLY, WALK_STAYS_DOWN } walk_process;

typedef struct walk_disk {
    simfs_t files;
    simfs_watch watch;
    ports_kfs_t port;
    uint64_t dies_at;
    bool is_full;
    bool mark_fails;
    bool is_broken;
    _Alignas(16) unsigned char bytes[WALK_DISK_BYTES];
} walk_disk;

typedef struct walk_app {
    bool gone;
    bool fails;
    bool crashes;
    uint8_t ends;
} walk_app;

typedef enum { WALK_GOES = 0, WALK_IS_REFUSED, WALK_IS_LEFT, WALK_NO_PLACE, WALK_NO_ROOM } walk_way;

typedef struct walk_world {
    walk_disk disk;
    rootplan plan;
    walk_app apps[WALK_APPS];
    uint8_t order_ends[WALK_NUMBERS];
    uint64_t number;
    uint64_t now_ms;
    uint8_t ordered;
    uint8_t wrote;
    uint8_t serves;
    uint8_t last;
    uint8_t before;
    uint8_t trying;
    bool reads_on;
    bool port_taken;
    bool is_counted;
    bool was_left;
    bool nobody_started;
    walk_process process;
    const char *fault;
} walk_world;

typedef enum {
    WALK_ORDER_A = 0,
    WALK_ORDER_B,
    WALK_ORDER_C,
    WALK_LOOK,
    WALK_LOOK_REFUSED,
    WALK_LOOK_KILLED_1,
    WALK_LOOK_KILLED_2,
    WALK_LOOK_KILLED_3,
    WALK_LOOK_KILLED_4,
    WALK_LOOK_KILLED_5,
    WALK_MINUTE,
    WALK_STOP,
    WALK_CRASH,
    WALK_FULL,
    WALK_PORT,
    WALK_START_KILLED_1,
    WALK_START_KILLED_2,
    WALK_START_KILLED_3,
    WALK_FAILS,
    WALK_CRASHES,
    WALK_GONE,
    WALK_LAST_GONE,
    WALK_MARK_STUCK,
    WALK_READS,
    WALK_LOOK_LEFT,
    WALK_LOOK_NO_PLACE,
    WALK_LOOK_NO_ROOM,
    WALK_STEPS
} walk_step;

__attribute__((warn_unused_result)) bool walk_disk_begin(walk_disk *disk);
void walk_disk_dies_at(walk_disk *disk, uint64_t step);
void walk_disk_revive(walk_disk *disk);
__attribute__((warn_unused_result)) bool walk_disk_is_dead(const walk_disk *disk);
void walk_disk_full(walk_disk *disk, bool is_full);
void walk_disk_watch_mark(walk_disk *disk);
void walk_disk_fails_once(walk_disk *disk);

enum { WALK_STARTS_MOST = 8 };

__attribute__((warn_unused_result)) const char *walk_digest(uint8_t app);
__attribute__((warn_unused_result)) uint8_t walk_app_of(const char *digest);
__attribute__((warn_unused_result)) bool walk_can_read(const walk_world *world, uint8_t app);
__attribute__((warn_unused_result)) bool walk_cannot_start(const walk_world *world, uint8_t app);
__attribute__((warn_unused_result)) bool walk_is_gone(const walk_world *world, uint8_t app);
void walk_blame(walk_world *world, const char *fault);
void walk_now_last(walk_world *world, uint8_t app);
void walk_dies(walk_world *world, walk_process how);

void walk_start(walk_world *world);
void walk_look(walk_world *world, walk_way way);

void walk_begin(walk_world *world, bool reads_on);
void walk_take(walk_world *world, walk_step step);
__attribute__((warn_unused_result)) const char *walk_step_name(walk_step step);

void walk_judge_start(walk_world *world, uint8_t app);
void walk_judge_refused(walk_world *world);
void walk_judge_told(walk_world *world);
void walk_judge_rest(walk_world *world);

#endif
