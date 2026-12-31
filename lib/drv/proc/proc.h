#ifndef LIB_DRV_PROC_PROC_H
#define LIB_DRV_PROC_PROC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/loop/drvport.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evhost/evhost.h"

enum {
    PROCD_RUNS_MAX = 21,
    PROCD_RUN_LIMIT = 4,
    PROCD_PROGRAMS_MAX = 128,
    PROCD_TEMPLATES_MAX = 32,
    PROCD_ENV_MAX = 16,
    PROCD_TEMPLATE_BYTES = 4096,
    PROCD_TEXT_BYTES = 65536,
    PROCD_TAG_BYTES = 128,
    PROCD_INSTANCE_MAX = 32,
    PROCD_PREFIX_BYTES = 64,
    PROCD_ORPHANS_MAX = 64,
    PROCD_SWEEP_WATCH_MS = 5000,
    PROCD_RUN_TEXT = PROCD_TEXT_BYTES + PROCD_TEMPLATE_BYTES + PROCD_TAG_BYTES,
    PROCD_ARGV_MAX = PROCD_TEMPLATES_MAX + 2,
    PROCD_STREAMS = 2,
    PROCD_PENDING_MAX = 32,
    PROCD_ANSWER_BYTES = PROC_EXITED_BYTES,
    PROCD_READ_BUDGET = 16,
    PROCD_WATCHES = 24,
    PROCD_KILL_GRACE_MS = 5000,
    PROCD_DRAIN_GRACE_MS = 1000,
    PROCD_POLL_MS = 50,
    PROCD_CHUNK_BYTES = 262144,
    PROCD_FLUSH_MS = 2000
};

typedef enum { PROCD_SLOT_NONE = 0, PROCD_SLOT_IDENT, PROCD_SLOT_UINT, PROCD_SLOT_PATH } procd_slot;

typedef enum { PROCD_FROM_REQUEST = 0, PROCD_FROM_RUN_ID } procd_source;

typedef enum { PROCD_FREE = 0, PROCD_WAITING, PROCD_STARTING, PROCD_RUNNING, PROCD_LOST } procd_state;

typedef enum { PROCD_CAUSE_NONE = 0, PROCD_CAUSE_KILL, PROCD_CAUSE_TIMEOUT } procd_cause;

typedef enum {
    PROCD_SWEEP_OFF = 0,
    PROCD_SWEEP_PENDING,
    PROCD_SWEEP_TERM,
    PROCD_SWEEP_KILL,
    PROCD_SWEEP_DONE,
    PROCD_SWEEP_FAILED
} procd_sweep_state;

typedef struct procd_orphan {
    int64_t group;
    uint64_t run_id;
    uint16_t kind;
    uint8_t named;
    uint8_t reserved[5];
} procd_orphan;

typedef struct procd_sweep {
    uint64_t since_ms;
    uint32_t state;
    uint32_t count;
    char prefix[PROCD_PREFIX_BYTES];
    procd_orphan orphans[PROCD_ORPHANS_MAX];
    pproc_found_t found[PROCD_ORPHANS_MAX];
} procd_sweep;

typedef struct procd_template {
    const char *prefix;
    const char *suffix;
    uint8_t slot;
    uint8_t source;
    uint8_t reserved[6];
} procd_template;

typedef struct procd_program {
    const char *name;
    const char *path;
    const procd_template *templates;
    const char *const *environment;
    uint32_t template_count;
    uint32_t env_count;
    uint64_t nproc_limit;
    uint64_t cpu_default_ms;
    uint64_t mem_default_bytes;
    bool untrusted;
    uint8_t reserved[7];
} procd_program;

typedef struct procd_kinds {
    uint16_t system;
    uint16_t start_wanted;
    uint16_t kill_wanted;
    uint16_t started;
    uint16_t exited;
    uint16_t killed;
    uint16_t timed_out;
    uint16_t unknown;
    uint16_t start_refused;
    uint16_t output_stored;
    uint16_t blob_stored;
} procd_kinds;

typedef struct procd_dirs_ops {
    int64_t (*open_dir)(void *ctx, const char *handle, size_t len);
    void (*close_dir)(void *ctx, int64_t descriptor);
} procd_dirs_ops;

typedef struct procd_dirs {
    const procd_dirs_ops *ops;
    void *ctx;
} procd_dirs;

typedef struct procd_scan_ops {
    pproc_scan_fn scan;
} procd_scan_ops;

typedef struct procd_config {
    evhost *host;
    ports_clock_t mono;
    const pproc_sys_t *sys;
    void *sys_ctx;
    procd_dirs dirs;
    blobs *store;
    const procd_program *programs;
    const char *work_root;
    const char *instance;
    const procd_scan_ops *scan;
    procd_kinds kinds;
    uint32_t program_count;
    uint32_t kill_grace_ms;
    uint32_t drain_grace_ms;
    uint32_t poll_ms;
    uint32_t run_limit;
    uint32_t flush_ms;
    bool watches;
} procd_config;

typedef struct procd_counts {
    uint64_t dropped_answers;
    uint64_t malformed;
    uint64_t refused;
    uint64_t kills_ignored;
    uint64_t output_bytes;
    uint64_t orphans;
} procd_counts;

typedef struct procd_run {
    pproc_t proc;
    pproc_exit_t exit_info;
    pproc_limits_t limits;
    uint64_t run_id;
    uint64_t starts;
    uint64_t request_seq;
    uint64_t kill_seq;
    uint64_t started_ms;
    uint64_t ended_ms;
    uint64_t out_bytes[PROCD_STREAMS];
    uint64_t since_ms[PROCD_STREAMS];
    int64_t cwd_fd;
    size_t cwd_len;
    uint32_t wall_limit_ms;
    uint32_t grace_ms;
    uint32_t state;
    uint32_t cause;
    uint32_t out_used[PROCD_STREAMS];
    uint32_t chunks[PROCD_STREAMS];
    uint8_t kill_reason;
    uint8_t truncated;
    bool exited;
    bool ended[PROCD_STREAMS];
    char cwd[PROC_CWD_BYTES_MAX + 1];
    char *argv[PROCD_ARGV_MAX];
    char *envp[PROCD_ENV_MAX + 2];
    char text[PROCD_RUN_TEXT];
} procd_run;

typedef struct procd_answer {
    uint16_t kind;
    uint16_t len;
    uint32_t reserved;
    _Alignas(8) unsigned char payload[PROCD_ANSWER_BYTES];
} procd_answer;

typedef struct procd {
    procd_config config;
    drv_inlet inlet;
    procd_counts counts;
    procd_sweep sweep;
    uint32_t answer_first;
    uint32_t answer_count;
    bool ready;
    _Alignas(8) unsigned char held[PROCD_ANSWER_BYTES];
    procd_answer answers[PROCD_PENDING_MAX];
    procd_run runs[PROCD_RUNS_MAX];
    _Alignas(16) unsigned char output[PROCD_RUNS_MAX][PROCD_STREAMS][PROCD_CHUNK_BYTES];
} procd;

__attribute__((warn_unused_result)) bool procd_init(procd *driver, const procd_config *config);
__attribute__((warn_unused_result)) drv procd_driver(procd *driver);
__attribute__((warn_unused_result)) uint32_t procd_active(const procd *driver);
__attribute__((warn_unused_result)) procd_counts procd_get_counts(const procd *driver);
__attribute__((warn_unused_result)) const procd_run *procd_run_of(const procd *driver, uint64_t run_id);

#endif
