#ifndef LIB_MOD_PROC_CATALOG_PROC_CATALOG_H
#define LIB_MOD_PROC_CATALOG_PROC_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    PROC_START_WANTED_BYTES = 80,
    PROC_STARTED_BYTES = 24,
    PROC_OUTPUT_STORED_BYTES = 56,
    PROC_EXITED_BYTES = 72,
    PROC_KILL_WANTED_BYTES = 24,
    PROC_KILLED_BYTES = 40,
    PROC_TIMED_OUT_BYTES = 48,
    PROC_UNKNOWN_BYTES = 24,
    PROC_START_REFUSED_BYTES = 24
};

enum {
    PROC_WALL_LIMIT_MAX_MS = 86400000,
    PROC_ARG_COUNT_MAX = 256,
    PROC_PROGRAM_BYTES_MAX = 64,
    PROC_CWD_BYTES_MAX = 256,
    PROC_CRED_REF_BYTES_MAX = 128,
    PROC_ARGS_BYTES_MAX = 64976,
    PROC_START_TAIL_MAX = 65424,
    PROC_STREAM_MASK_MAX = 3,
    PROC_GRACE_MAX_MS = 60000,
    PROC_CHUNK_BYTES_MAX = 1048576,
    PROC_HASH_BYTES = 32,
    PROC_TRUNCATED_MAX = 15
};

enum { PROC_STREAM_STDOUT = 1, PROC_STREAM_STDERR = 2 };

enum { PROC_TERM_EXITED = 1, PROC_TERM_SIGNALED = 2 };

enum { PROC_KILL_CANCEL = 1, PROC_KILL_TIMEOUT_POLICY = 2, PROC_KILL_LIMIT_EXCEEDED = 3, PROC_KILL_SHUTDOWN = 4 };

enum { PROC_UNKNOWN_AGAIN = 1, PROC_UNKNOWN_LOST_CHILD = 2, PROC_UNKNOWN_WAIT_FAILED = 3 };

enum {
    PROC_REFUSED_AT_LIMIT = 1,
    PROC_REFUSED_NOT_ALLOWED = 2,
    PROC_REFUSED_BAD_CWD = 3,
    PROC_REFUSED_EXEC_FAILED = 4,
    PROC_REFUSED_BAD_ARGS = 5
};

enum { PROC_CUT_STDOUT = 1, PROC_CUT_STDERR = 2, PROC_LOST_STDOUT = 4, PROC_LOST_STDERR = 8 };

typedef struct proc_start_wanted {
    uint64_t starts;
    uint64_t run_id;
    uint64_t corr_id;
    int64_t deadline_us;
    uint32_t wall_limit_ms;
    uint32_t cpu_limit_ms;
    uint64_t mem_limit_bytes;
    uint64_t output_limit_bytes;
    uint32_t output_limit_chunks;
    uint16_t arg_count;
    uint16_t program_bytes;
    uint16_t cwd_bytes;
    uint16_t cred_ref_bytes;
    uint32_t args_bytes;
    uint8_t stream_mask;
    uint8_t reserved[7];
} proc_start_wanted;

typedef struct proc_started {
    uint64_t starts;
    uint64_t run_id;
    uint64_t request_seq;
} proc_started;

typedef struct proc_output_stored {
    uint64_t run_id;
    uint32_t index;
    uint32_t length;
    uint8_t stream;
    uint8_t reserved[7];
    uint8_t hash[PROC_HASH_BYTES];
} proc_output_stored;

typedef struct proc_exited {
    uint64_t run_id;
    uint64_t request_seq;
    uint64_t wall_time_us;
    uint64_t user_time_us;
    uint64_t sys_time_us;
    uint64_t max_rss_bytes;
    uint32_t stdout_chunks;
    uint32_t stderr_chunks;
    int32_t exit_code;
    int32_t signal;
    uint8_t term_kind;
    uint8_t output_truncated;
    uint8_t reserved[6];
} proc_exited;

typedef struct proc_kill_wanted {
    uint64_t starts;
    uint64_t run_id;
    uint32_t grace_ms;
    uint8_t reason;
    uint8_t reserved[3];
} proc_kill_wanted;

typedef struct proc_killed {
    uint64_t run_id;
    uint64_t request_seq;
    uint64_t wall_time_us;
    uint32_t stdout_chunks;
    uint32_t stderr_chunks;
    int32_t signal;
    uint8_t reason;
    uint8_t output_truncated;
    uint8_t reserved[2];
} proc_killed;

typedef struct proc_timed_out {
    uint64_t run_id;
    uint64_t request_seq;
    uint64_t wall_time_us;
    uint32_t stdout_chunks;
    uint32_t stderr_chunks;
    uint32_t wall_limit_ms;
    int32_t signal;
    uint8_t killed_cleanly;
    uint8_t output_truncated;
    uint8_t reserved[6];
} proc_timed_out;

typedef struct proc_unknown {
    uint64_t run_id;
    uint64_t request_seq;
    uint16_t request_kind;
    uint8_t reason;
    uint8_t reserved[5];
} proc_unknown;

typedef struct proc_start_refused {
    uint64_t run_id;
    uint64_t request_seq;
    uint8_t reason;
    uint8_t reserved[7];
} proc_start_refused;

_Static_assert(sizeof(proc_start_wanted) == PROC_START_WANTED_BYTES, "start_wanted is 80 bytes");
_Static_assert(offsetof(proc_start_wanted, wall_limit_ms) == 32, "start_wanted.wall_limit_ms at 32");
_Static_assert(offsetof(proc_start_wanted, output_limit_chunks) == 56, "start_wanted.output_limit_chunks at 56");
_Static_assert(offsetof(proc_start_wanted, arg_count) == 60, "start_wanted.arg_count at 60");
_Static_assert(offsetof(proc_start_wanted, args_bytes) == 68, "start_wanted.args_bytes at 68");
_Static_assert(offsetof(proc_start_wanted, stream_mask) == 72, "start_wanted.stream_mask at 72");
_Static_assert(sizeof(proc_started) == PROC_STARTED_BYTES, "started is 24 bytes");
_Static_assert(sizeof(proc_output_stored) == PROC_OUTPUT_STORED_BYTES, "output_stored is 56 bytes");
_Static_assert(offsetof(proc_output_stored, stream) == 16, "output_stored.stream at 16");
_Static_assert(offsetof(proc_output_stored, hash) == 24, "output_stored.hash at 24");
_Static_assert(sizeof(proc_exited) == PROC_EXITED_BYTES, "exited is 72 bytes");
_Static_assert(offsetof(proc_exited, stdout_chunks) == 48, "exited.stdout_chunks at 48");
_Static_assert(offsetof(proc_exited, term_kind) == 64, "exited.term_kind at 64");
_Static_assert(sizeof(proc_kill_wanted) == PROC_KILL_WANTED_BYTES, "kill_wanted is 24 bytes");
_Static_assert(offsetof(proc_kill_wanted, reason) == 20, "kill_wanted.reason at 20");
_Static_assert(sizeof(proc_killed) == PROC_KILLED_BYTES, "killed is 40 bytes");
_Static_assert(offsetof(proc_killed, signal) == 32, "killed.signal at 32");
_Static_assert(offsetof(proc_killed, reason) == 36, "killed.reason at 36");
_Static_assert(sizeof(proc_timed_out) == PROC_TIMED_OUT_BYTES, "timed_out is 48 bytes");
_Static_assert(offsetof(proc_timed_out, wall_limit_ms) == 32, "timed_out.wall_limit_ms at 32");
_Static_assert(offsetof(proc_timed_out, killed_cleanly) == 40, "timed_out.killed_cleanly at 40");
_Static_assert(sizeof(proc_unknown) == PROC_UNKNOWN_BYTES, "unknown is 24 bytes");
_Static_assert(offsetof(proc_unknown, reason) == 18, "unknown.reason at 18");
_Static_assert(sizeof(proc_start_refused) == PROC_START_REFUSED_BYTES, "start_refused is 24 bytes");
_Static_assert(offsetof(proc_start_refused, reason) == 16, "start_refused.reason at 16");
_Static_assert(offsetof(proc_start_wanted, run_id) == offsetof(proc_kill_wanted, run_id), "run_id at one offset");

extern const ev_entry proc_start_wanted_entry;
extern const ev_entry proc_started_entry;
extern const ev_entry proc_output_stored_entry;
extern const ev_entry proc_exited_entry;
extern const ev_entry proc_kill_wanted_entry;
extern const ev_entry proc_killed_entry;
extern const ev_entry proc_timed_out_entry;
extern const ev_entry proc_unknown_entry;
extern const ev_entry proc_start_refused_entry;
extern const ev_catalog proc_library;

#endif
