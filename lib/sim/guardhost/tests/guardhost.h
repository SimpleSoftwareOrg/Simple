#ifndef LIB_SIM_GUARDHOST_TESTS_GUARDHOST_H
#define LIB_SIM_GUARDHOST_TESTS_GUARDHOST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/sim/guardhost/tests/guardhost_app.h"

enum {
    GUARDHOST_REFUSAL_LIMIT = 8,
    GUARDHOST_GROUP_BYTES = RAWFILE_MIN_GROUP_BYTES,
    GUARDHOST_WINDOW_BYTES = RAWFILE_MIN_WINDOW_BYTES,
    GUARDHOST_MEMORY_BYTES = 1048576,
    GUARDHOST_KINDS = 32,
    GUARDHOST_REFS = 32,
    GUARDHOST_INSTANCES = 4
};

typedef struct guardhost_room {
    _Alignas(8) unsigned char memory[GUARDHOST_MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[sizeof(stepguard_counts)];
    evplan_kind kinds[GUARDHOST_KINDS];
    evplan_ref refs[GUARDHOST_REFS];
    evplan_instance instances[GUARDHOST_INSTANCES];
} guardhost_room;

typedef struct guardhost_log {
    uint32_t started;
    uint32_t refused;
    uint32_t many;
    uint32_t quiet;
    uint32_t refused_before_many;
    uint64_t start_seq;
    uint64_t many_cause;
    stepguard_many last_many;
} guardhost_log;

__attribute__((warn_unused_result)) bool guardhost_new(void);
__attribute__((warn_unused_result)) bool guardhost_open(void);
__attribute__((warn_unused_result)) bool guardhost_is_open(void);
__attribute__((warn_unused_result)) bool guardhost_ask_push(void);
__attribute__((warn_unused_result)) evhost_rc guardhost_drain(void);
__attribute__((warn_unused_result)) evhost_rc guardhost_seconds(uint32_t count);
__attribute__((warn_unused_result)) ports_kfs_t guardhost_files(void);
__attribute__((warn_unused_result)) evplan_tables guardhost_tables(guardhost_room *room);
__attribute__((warn_unused_result)) bool guardhost_read(guardhost_log *log);
__attribute__((warn_unused_result)) bool guardhost_replay_is_same(void);

#endif
