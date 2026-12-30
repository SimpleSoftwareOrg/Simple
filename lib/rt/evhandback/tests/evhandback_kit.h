#ifndef LIB_RT_EVHANDBACK_TESTS_EVHANDBACK_KIT_H
#define LIB_RT_EVHANDBACK_TESTS_EVHANDBACK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhandback/evhandback.h"
#include "lib/rt/evhandback/tests/evhandback_app.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    HB_KIT_DISK_BYTES = 1152 * 1024,
    HB_KIT_DATA_CAP = 1024 * 1024,
    HB_KIT_FILES = 8,
    HB_KIT_GROUP_BYTES = RAWFILE_MIN_GROUP_BYTES,
    HB_KIT_WINDOW_BYTES = RAWFILE_MIN_WINDOW_BYTES,
    HB_KIT_BLOCK_BYTES = 512,
    HB_KIT_HOST_MEMORY = 2 * 1024 * 1024,
    HB_KIT_Q_LAST = 1,
    HB_KIT_Q_ASKS = 2,
    HB_KIT_Q_STARTS = 3
};

typedef struct evhandback_kit_peer {
    const ev_application *application;
    evhost host;
    _Alignas(8) unsigned char memory[HB_KIT_HOST_MEMORY];
    bool locked;
    bool open_failed;
    bool write_refusal_on_close;
    uint16_t refusal_reason;
    uint32_t refusal_count;
    bool answer_offset_enabled;
    uint64_t answer_offset;
    uint32_t open_calls;
    uint32_t push_calls;
    uint32_t run_calls;
    uint32_t look_calls;
    uint32_t close_calls;
    evhost_skip_rule last_skip_rule;
    uint16_t last_skip_count;
    uint64_t last_pushed_values[16];
    uint32_t last_pushed_count;
    evhost_rc force_open;
    evhost_rc force_push;
    evhost_rc force_run;
    bool force_run_forever;
    uint32_t steps_of_forced_runs;
    uint32_t searching_runs;
    bool ask_may_wait;
    bool passes_idle_on;
    bool hides_steps;
    uint32_t leftover_runs;
    bool force_look_fail;
    bool force_look_oversize;
    uint32_t group_bytes;
    ports_kfs_t work_files;
    core_str_t work_name;
} evhandback_kit_peer;

extern simfs_t evhandback_kit_fs;
extern simclock_t evhandback_kit_clock;
extern simrng_t evhandback_kit_rng;
extern rawfile_guard evhandback_kit_guard;
extern evhandback_kit_peer evhandback_kit_new;
extern evhandback_kit_peer evhandback_kit_old;
extern evhandback_answers evhandback_kit_answers;
extern evhandback_report evhandback_kit_report;
extern evhost_report evhandback_kit_seed_report;
extern unsigned char evhandback_kit_buffer[EVHANDBACK_MIN_BUFFER_BYTES];

__attribute__((warn_unused_result)) core_str_t evhandback_kit_source_name(void);
__attribute__((warn_unused_result)) core_str_t evhandback_kit_work_name(void);
__attribute__((warn_unused_result)) bool evhandback_kit_reset(void);
__attribute__((warn_unused_result)) evhandback_program evhandback_kit_program(evhandback_kit_peer *peer, uint16_t max_reason);
__attribute__((warn_unused_result)) evhandback_config evhandback_kit_config(const evhandback_program *new_prog, const evhandback_program *old_prog,
                                                                            const evhost_input *inputs, uint32_t input_count);
__attribute__((warn_unused_result)) bool evhandback_kit_seed_source(uint32_t ask_count);
__attribute__((warn_unused_result)) uint64_t evhandback_kit_next_seq(core_str_t name);
__attribute__((warn_unused_result)) bool evhandback_kit_append_refusal(core_str_t name, uint16_t reason, uint64_t seq);
__attribute__((warn_unused_result)) bool evhandback_kit_append_bad_refusal(core_str_t name, uint32_t len, uint64_t seq);

#endif
