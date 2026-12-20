/* lib/sim/hostsim/hostsim_unix.h: simulated Unix-domain listener twin over punix_sys_t. */
#ifndef LIB_SIM_HOSTSIM_HOSTSIM_UNIX_H
#define LIB_SIM_HOSTSIM_HOSTSIM_UNIX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/io/posix_unix/posix_unix.h"
#include "lib/sim/simclock/simclock.h"

enum {
    HOSTSIM_UNIX_CLIENTS = 16,
    HOSTSIM_UNIX_CHUNKS = 8,
    HOSTSIM_UNIX_REQ_BYTES = 4096,
    HOSTSIM_UNIX_ANS_BYTES = 4096,
    HOSTSIM_UNIX_LISTENER_HANDLE = 3,
    HOSTSIM_UNIX_FIRST_HANDLE = 16,
    HOSTSIM_UNIX_FIRST_SOCK_HANDLE = HOSTSIM_UNIX_FIRST_HANDLE + HOSTSIM_UNIX_CLIENTS
};

typedef struct hostsim_unix_chunk {
    uint64_t at_ms;
    uint32_t end;
    uint32_t reserved;
} hostsim_unix_chunk;

typedef struct hostsim_unix_client {
    uint64_t arrive_ms;
    uint64_t end_ms;
    uint64_t reset_ms;
    uint64_t accepted_ms;
    uint64_t closed_ms;
    hostsim_unix_chunk chunks[HOSTSIM_UNIX_CHUNKS];
    uint32_t chunk_count;
    uint32_t request_len;
    uint32_t taken;
    uint32_t answer_len;
    uint32_t closes;
    bool accepted;
    bool closed;
    bool refused;
    unsigned char request[HOSTSIM_UNIX_REQ_BYTES];
    unsigned char answer[HOSTSIM_UNIX_ANS_BYTES];
} hostsim_unix_client;

typedef struct hostsim_unix {
    simclock_t clock;
    simclock_t *clock_ptr; /* caller-provided clock, or &clock by default */
    char stage_dir[PUNIX_PATH_MAX + 1u];
    char stage_sock[PUNIX_PATH_MAX + 1u];
    char stage_old[PUNIX_PATH_MAX + 1u];
    char path[PUNIX_PATH_MAX + 1u];
    uint32_t mode;
    uint32_t stage_mode;
    uint8_t old_kind;
    bool stage_exists;
    bool sock_staged;
    bool old_staged;
    bool bound;
    bool listening;
    bool live_elsewhere;
    bool not_socket;
    bool stale_socket;
    int32_t listener_handle;
    int32_t next_sock_handle;
    uint64_t moves;
    uint32_t client_count;
    hostsim_unix_client clients[HOSTSIM_UNIX_CLIENTS];
} hostsim_unix;

void hostsim_unix_init(hostsim_unix *u, uint64_t start_ms);
/* Initialise using an existing clock (e.g. &sim.clock); falls back to own clock at 0 if clock is NULL. */
void hostsim_unix_init_clock(hostsim_unix *u, simclock_t *clock);
const punix_sys_t *hostsim_unix_table(void);
uint64_t hostsim_unix_now(const hostsim_unix *u);
void hostsim_unix_advance(hostsim_unix *u, uint64_t millis);

typedef struct hostsim_unix_span {
    const void *ptr;
    uint32_t len;
} hostsim_unix_span;

uint32_t hostsim_unix_client_at(hostsim_unix *u, uint64_t at_ms, const void *bytes, uint32_t len);
bool hostsim_unix_client_more(hostsim_unix *u, uint32_t client, uint64_t at_ms, hostsim_unix_span data);
bool hostsim_unix_client_end(hostsim_unix *u, uint32_t client, uint64_t at_ms);
bool hostsim_unix_client_reset(hostsim_unix *u, uint32_t client, uint64_t at_ms);
const hostsim_unix_client *hostsim_unix_client_of(const hostsim_unix *u, uint32_t client);
bool hostsim_unix_settled(const hostsim_unix *u, uint32_t client);

#endif
