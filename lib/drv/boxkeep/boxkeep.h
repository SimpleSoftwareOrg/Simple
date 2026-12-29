#ifndef LIB_DRV_BOXKEEP_BOXKEEP_H
#define LIB_DRV_BOXKEEP_BOXKEEP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/boxout/boxout.h"
#include "lib/fmt/attemptfile/attemptfile.h"
#include "lib/fmt/boxorder/boxorder.h"
#include "lib/io/posix_proc/posix_proc.h"

enum { BOXKEEP_SCRATCH_BYTES = 65536 };

typedef enum boxkeep_rc {
    BOXKEEP_RUNS = 0,
    BOXKEEP_ENDED,
    BOXKEEP_GONE,
    BOXKEEP_WRONG_CALL,
    BOXKEEP_LOCK_BUSY,
    BOXKEEP_LOCK_FAILED,
    BOXKEEP_KEY_CLOSED,
    BOXKEEP_HAS_STARTED,
    BOXKEEP_HAS_END,
    BOXKEEP_HAS_STOP,
    BOXKEEP_UNREADABLE,
    BOXKEEP_NO_SPEC,
    BOXKEEP_OTHER_ORDER,
    BOXKEEP_BAD_ORDER,
    BOXKEEP_NOT_WRITTEN,
    BOXKEEP_NOT_STARTED
} boxkeep_rc;

typedef struct boxkeep_config {
    ports_kfs_t files;
    ports_lock_t lock;
    ports_clock_t clock;
    const pproc_sys_t *sys;
    void *sys_ctx;
    core_str_t lock_folder;
    uint64_t boot;
    uint64_t limits[BOXOUT_STREAMS];
    uint32_t lock_wait_ms;
    uint32_t output_wait_ms;
    uint32_t start_wait_ms;
    uint32_t turn_wait_ms;
    uint32_t drain_ms;
    uint32_t retry_ms;
    uint32_t stop_look_ms;
    uint32_t term_wait_ms;
    uint32_t clear_limit_ms;
    uint32_t clear_again_ms;
    uint32_t clear_retry_ms;
    uint32_t clear_gap_ms;
} boxkeep_config;

typedef enum boxkeep_phase { BOXKEEP_IDLE = 0, BOXKEEP_STARTING, BOXKEEP_RUNNING, BOXKEEP_CLEARING, BOXKEEP_ENDING } boxkeep_phase;

typedef struct boxkeep_clear {
    pproc_t command;
    uint64_t next_ms;
    uint64_t limit_at_ms;
    uint32_t wanted;
    uint32_t failed;
    bool runs;
} boxkeep_clear;

typedef struct boxkeep {
    boxkeep_config config;
    attemptfile_key key;
    boxkeep_phase phase;
    int32_t code;
    bool exited;
    bool failing;
    bool gone;
    bool closed[BOXOUT_STREAMS];
    uint64_t drain_from_ms;
    uint64_t retry_at_ms;
    uint64_t wall_limit_ms;
    uint64_t wall_at_ms;
    uint64_t look_at_ms;
    uint64_t kill_at_ms;
    attemptfile_cause reason;
    attemptfile_cause cause;
    pproc_t program;
    boxkeep_clear clear;
    pproc_exit_t exit;
    boxorder order;
    attemptfile_closed closed_keys;
    char names[BOXORDER_STOP + 1][BOXORDER_NAME_BYTES];
    char records[ATTEMPTFILE_END + 1][ATTEMPTFILE_NAME_BYTES];
    char order_store[BOXORDER_BYTES];
    char scratch[BOXKEEP_SCRATCH_BYTES];
    boxout out;
} boxkeep;

__attribute__((warn_unused_result)) boxkeep_rc boxkeep_begin(boxkeep *keep, const boxkeep_config *config, const attemptfile_key *key);
__attribute__((warn_unused_result)) boxkeep_rc boxkeep_settle(boxkeep *keep, const boxkeep_config *config, const attemptfile_key *key);
__attribute__((warn_unused_result)) boxkeep_rc boxkeep_turn(boxkeep *keep, uint32_t *wait_ms);

#endif
