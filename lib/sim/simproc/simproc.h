#ifndef LIB_SIM_SIMPROC_SIMPROC_H
#define LIB_SIM_SIMPROC_SIMPROC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "lib/sim/simrng/simrng.h"

enum {
    SIMPROC_PROGRAMS = 16,
    SIMPROC_CHILDREN = 16,
    SIMPROC_PIPES = 64,
    SIMPROC_FDS = 128,
    SIMPROC_LOG = 512,
    SIMPROC_TEXT_BYTES = 1024,
    SIMPROC_PIPE_BYTES = 65536,
    SIMPROC_STREAMS = 2
};

enum {
    SIMPROC_NULL_FD = 99,
    SIMPROC_FIRST_FD = 100,
    SIMPROC_FIRST_PARENT = 1000,
    SIMPROC_FIRST_PID = 4000,
    SIMPROC_NOFILE = 1024,
    SIMPROC_EXEC_FAILED = 127
};

typedef enum { SIMPROC_EXITS = 0, SIMPROC_DIES, SIMPROC_HANGS } simproc_end_kind;

typedef enum {
    SIMPROC_FREE = 0,
    SIMPROC_BUILDING,
    SIMPROC_RUNNING,
    SIMPROC_ENDED,
    SIMPROC_REAPED,
    SIMPROC_ORPHAN
} simproc_state;

typedef enum {
    SIMPROC_CALL_NONE = 0,
    SIMPROC_CALL_PIPE2,
    SIMPROC_CALL_FORK,
    SIMPROC_CALL_EXECVE,
    SIMPROC_CALL_EXIT,
    SIMPROC_CALL_READ,
    SIMPROC_CALL_CLOSE,
    SIMPROC_CALL_KILL,
    SIMPROC_CALL_WAIT4,
    SIMPROC_CALL_WAITID,
    SIMPROC_CALL_PIDFD_OPEN,
    SIMPROC_CALL_SCAN,
    SIMPROC_CALL_WRITE
} simproc_call;

typedef enum { SIMPROC_FD_FREE = 0, SIMPROC_FD_READ, SIMPROC_FD_WRITE, SIMPROC_FD_PIDFD } simproc_fd_kind;

typedef struct simproc_chunk {
    uint64_t at_ms;
    const void *bytes;
    uint32_t len;
    uint32_t stream;
} simproc_chunk;

typedef struct simproc_program {
    const char *path;
    const char *word;
    const simproc_chunk *chunks;
    uint32_t chunk_count;
    uint32_t end;
    int32_t code;
    int32_t exec_error;
    uint64_t end_ms;
    uint64_t hold_ms;
    uint64_t user_us;
    uint64_t system_us;
    uint64_t rss_bytes;
    bool ignores_term;
    bool leaves_orphan;
    bool orphan_stuck;
    bool reads_input;
} simproc_program;

typedef struct simproc_fault {
    uint32_t call;
    uint32_t skip;
    int32_t error;
} simproc_fault;

typedef struct simproc_child {
    int64_t pid;
    uint64_t started_ms;
    uint64_t ended_ms;
    uint64_t buffered[SIMPROC_STREAMS];
    uint64_t read_offset[SIMPROC_STREAMS];
    uint64_t args_len;
    uint64_t env_len;
    pproc_limits_t limits;
    int32_t program;
    int32_t status;
    int32_t signal_number;
    int32_t cwd_fd;
    uint32_t state;
    uint32_t written;
    uint32_t read_chunk[SIMPROC_STREAMS];
    uint32_t arg_count;
    uint32_t env_count;
    bool deathsig;
    char args[SIMPROC_TEXT_BYTES];
    char env[SIMPROC_TEXT_BYTES];
    uint64_t input_len;
    uint64_t input_waiting;
    bool input;
    bool input_ended;
    char input_text[SIMPROC_TEXT_BYTES];
} simproc_child;

typedef struct simproc_pipe {
    int64_t error_number;
    uint64_t error_len;
    int32_t child;
    uint32_t stream;
    bool used;
    bool read_open;
    bool write_open;
    bool input;
} simproc_pipe;

typedef struct simproc_fd {
    uint32_t kind;
    int32_t pipe_index;
    int64_t pid;
} simproc_fd;

typedef struct simproc_entry {
    uint64_t at_ms;
    int64_t target;
    int64_t result;
    uint32_t call;
    uint32_t reserved;
} simproc_entry;

typedef struct simproc {
    ports_clock_t clock;
    simrng_t random;
    uint64_t seed;
    int64_t parent_pid;
    int64_t next_pid;
    int32_t building;
    int32_t program_count;
    uint32_t log_count;
    uint32_t death_kills;
    uint32_t orphans;
    uint32_t parent_deaths;
    bool no_pidfd;
    simproc_fault fault;
    simproc_program programs[SIMPROC_PROGRAMS];
    uint32_t starts[SIMPROC_PROGRAMS];
    simproc_child children[SIMPROC_CHILDREN];
    simproc_pipe pipes[SIMPROC_PIPES];
    simproc_fd fds[SIMPROC_FDS];
    simproc_entry log[SIMPROC_LOG];
} simproc;

__attribute__((warn_unused_result)) bool simproc_init(simproc *world, ports_clock_t clock, uint64_t seed);
__attribute__((warn_unused_result)) bool simproc_program_add(simproc *world, const simproc_program *program);
void simproc_fault_arm(simproc *world, const simproc_fault *fault);
__attribute__((warn_unused_result)) const pproc_sys_t *simproc_table(void);
__attribute__((warn_unused_result)) int64_t simproc_sys_execve(void *ctx, const char *path, char *const argv[], char *const envp[]);
void simproc_settle(simproc *world);
__attribute__((warn_unused_result)) uint32_t simproc_starts(const simproc *world, const char *path);
__attribute__((warn_unused_result)) uint32_t simproc_starts_with(const simproc *world, const char *path, const char *word);
__attribute__((warn_unused_result)) const simproc_child *simproc_child_of(const simproc *world, int64_t pid);
__attribute__((warn_unused_result)) uint32_t simproc_open_fds(const simproc *world);
void simproc_parent_died(simproc *world);
__attribute__((warn_unused_result)) int64_t simproc_scan(void *ctx, const char *tag, pproc_found_t *found, uint32_t capacity);
__attribute__((warn_unused_result)) uint32_t simproc_orphans_alive(const simproc *world);

#endif
