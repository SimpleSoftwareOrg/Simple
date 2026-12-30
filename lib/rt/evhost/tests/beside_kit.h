#ifndef LIB_RT_EVHOST_TESTS_BESIDE_KIT_H
#define LIB_RT_EVHOST_TESTS_BESIDE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evhost/tests/kit.h"

enum { BESIDE_SYSTEMS = 4, BESIDE_PARTS = 2, BESIDE_FOLDS = 6, BESIDE_FILE_BYTES = 1024 * 1024, BESIDE_LOUD = 100, BESIDE_VALUE = 700 };
enum { BESIDE_REPORT_WORDS = 18, BESIDE_GIVEN_WORDS = 11 };

typedef enum { BESIDE_OLD = 0, BESIDE_NEW = 1, BESIDE_BOXES = 2 } beside_box;

typedef enum {
    BESIDE_SAME = 0,
    BESIDE_LOUD_FOLD,
    BESIDE_NEW_KINDS,
    BESIDE_NEW_SYSTEMS,
    BESIDE_NEW_LINK,
    BESIDE_LATE_LINK,
    BESIDE_OLD_LINK,
    BESIDE_FEWER_KINDS,
    BESIDE_FEWER_SYSTEMS,
    BESIDE_CHANGES
} beside_change;

typedef struct beside_states {
    desk_tally front;
    work_sum back;
    audit_seen audit;
} beside_states;

typedef struct beside_ending {
    evhost_rc result;
    uint64_t report[BESIDE_REPORT_WORDS];
    evhost_skipped skipped[EVHOST_MAX_SKIPPED_KINDS];
    beside_states states;
    uint64_t next_seq[EV_MAX_SYSTEMS];
    uint64_t starts;
    uint32_t delivered;
    uint64_t given[KIT_SEEN][BESIDE_GIVEN_WORDS];
    uint32_t file_crc;
    uint64_t file_bytes;
} beside_ending;

extern evhost_beside beside_fold;
extern uint32_t beside_apart;

__attribute__((warn_unused_result)) bool beside_start(beside_change change);
__attribute__((warn_unused_result)) evhost_config beside_config(beside_box box);
__attribute__((warn_unused_result)) const beside_states *beside_states_of(beside_box box);
__attribute__((warn_unused_result)) bool beside_traffic(uint64_t from, uint32_t count);
__attribute__((warn_unused_result)) evhost_rc beside_begin(void);
__attribute__((warn_unused_result)) bool beside_catch_up(uint64_t cost);
__attribute__((warn_unused_result)) bool beside_switch_is_a_start(void);
__attribute__((warn_unused_result)) bool beside_play(const uint8_t *bytes, size_t count);

#endif
