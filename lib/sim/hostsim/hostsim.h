#ifndef LIB_SIM_HOSTSIM_HOSTSIM_H
#define LIB_SIM_HOSTSIM_HOSTSIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/root/root.h"
#include "lib/drv/root/src/root_internal.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    HOSTSIM_RUNNING = -1,
    HOSTSIM_STUCK = -2,
    HOSTSIM_CRASHED = -3,
    HOSTSIM_NOT_QUIET = -4
};

enum {
    HOSTSIM_CLIENTS = 16,
    HOSTSIM_CHUNKS = 8,
    HOSTSIM_REQUEST_BYTES = 81920,
    HOSTSIM_ANSWER_BYTES = 331776,
    HOSTSIM_RULES = 16,
    HOSTSIM_EXCHANGE_LOG = 64,
    HOSTSIM_LINES = 128,
    HOSTSIM_LINE_BYTES = 512,
    HOSTSIM_WORDS = 12,
    HOSTSIM_WORD_BYTES = 128,
    HOSTSIM_CREDENTIALS_BYTES = 1024,
    HOSTSIM_DATA_FILES = 8,
    HOSTSIM_DATA_BYTES = 50331648,
    HOSTSIM_BLOB_FILES = 64,
    HOSTSIM_BLOB_BYTES = 8388608,
    HOSTSIM_SECRET_FILES = 2,
    HOSTSIM_SECRET_BYTES = 65536,
    HOSTSIM_KEY_FILES = 2,
    HOSTSIM_KEY_BYTES = 196608,
    HOSTSIM_STORAGE_SLACK = 65536,
    HOSTSIM_PORT = 8080,
    HOSTSIM_CLOCK_START_MS = 5000,
    HOSTSIM_WALL_START = 1800000000,
    HOSTSIM_RANDOM_SEED = 61,
    HOSTSIM_QUIESCE_MOST_MS = 600000,
    HOSTSIM_STUCK_TURNS = 100000,
    HOSTSIM_LISTENER_HANDLE = 3,
    HOSTSIM_KEYS_HANDLE = 4,
    HOSTSIM_PAGES_HANDLE = 5,
    HOSTSIM_LINE_HANDLE = 6,
    HOSTSIM_FIRST_HANDLE = 16
};

enum { HOSTSIM_PLACE_DATA = 1, HOSTSIM_PLACE_BLOBS, HOSTSIM_PLACE_SECRETS, HOSTSIM_PLACE_KEYS };

typedef https_outcome (*hostsim_serve_fn)(void *context, const https_exchange *call, https_reply *reply);

typedef struct hostsim_serve_ops {
    hostsim_serve_fn serve;
} hostsim_serve_ops;

typedef struct hostsim_process_ops {
    void (*ended)(void *context);
} hostsim_process_ops;

typedef struct hostsim_probe {
    const ev_module *module;
    const clockwake_probe *probe;
} hostsim_probe;

typedef struct hostsim_gap {
    uint16_t system;
    uint16_t instance;
    uint16_t binding;
    uint16_t reserved;
    uint32_t need_s;
    uint32_t wake_s;
    uint32_t due_s;
    uint32_t now_s;
} hostsim_gap;

typedef struct hostsim_place {
    void *storage;
    size_t storage_bytes;
    size_t data_bytes;
} hostsim_place;

typedef struct hostsim_config {
    const root_config *root;
    const char *credentials;
    const char *origin;
    ports_kfs_t data;
    int64_t wall_start;
    const hostsim_serve_ops *serve;
    void *serve_context;
    hostsim_place blobs;
    simfs_t *data_place;
    const hostsim_process_ops *process_ended;
    void *process_context;
    const char *line_port;
} hostsim_config;

typedef struct hostsim_answer {
    core_str_t host;
    core_str_t path;
    core_str_t body;
    uint16_t status;
    uint8_t outcome;
    uint8_t exchanged;
    uint32_t retry_after_s;
    uint32_t times;
    uint32_t delay_ms;
} hostsim_answer;

typedef struct hostsim_rule {
    hostsim_answer answer;
    uint32_t used;
    uint32_t reserved;
} hostsim_rule;

typedef struct hostsim_exchange {
    uint64_t at_ms;
    uint32_t rule;
    uint32_t reserved;
} hostsim_exchange;

typedef struct hostsim_wire_copy {
    unsigned char *bytes;
    size_t capacity;
    size_t method_len;
    size_t host_len;
    size_t path_len;
    size_t content_type_len;
    size_t authorization_len;
    size_t body_len;
    size_t header_name_len[HTTPS_HEADERS];
    size_t header_value_len[HTTPS_HEADERS];
    bool recorded;
    bool truncated;
    uint8_t header_count;
    uint8_t reserved[5];
} hostsim_wire_copy;

typedef struct hostsim_request {
    core_str_t path;
    core_str_t token;
    core_str_t headers;
    core_str_t body;
} hostsim_request;

typedef struct hostsim_chunk {
    uint64_t at_ms;
    uint32_t end;
    uint32_t reserved;
} hostsim_chunk;

typedef struct hostsim_client {
    uint64_t arrive_ms;
    uint64_t end_ms;
    uint64_t reset_ms;
    uint64_t accepted_ms;
    uint64_t closed_ms;
    hostsim_chunk chunks[HOSTSIM_CHUNKS];
    uint32_t chunk_count;
    uint32_t request_len;
    uint32_t taken;
    uint32_t answer_len;
    uint32_t closes;
    bool accepted;
    bool closed;
    bool refused;
    bool dropped;
    uint8_t handle;
    unsigned char request[HOSTSIM_REQUEST_BYTES];
    unsigned char answer[HOSTSIM_ANSWER_BYTES];
} hostsim_client;

typedef struct hostsim_line {
    bool error;
    uint64_t said_ms;
    char text[HOSTSIM_LINE_BYTES];
} hostsim_line;

typedef struct hostsim {
    hostsim_config config;
    root_world world;
    root_memory memory;
    root_job job;
    root_words words;
    simclock_t clock;
    simrng_t random;
    simfs_t data_fs;
    simfs_t blob_fs;
    simfs_t secret_fs;
    simfs_t key_fs;
    plis_t listener;
    plis_t keys_listener;
    plis_t pages_listener;
    plis_t line_listener;
    rawfile_guard guard;
    evreplay replay;
    hostsim_rule rules[HOSTSIM_RULES];
    hostsim_exchange exchange_log[HOSTSIM_EXCHANGE_LOG];
    hostsim_wire_copy *sent;
    hostsim_line lines[HOSTSIM_LINES];
    char *word_list[HOSTSIM_WORDS];
    char word_bytes[HOSTSIM_WORDS][HOSTSIM_WORD_BYTES];
    char credentials[HOSTSIM_CREDENTIALS_BYTES];
    uint64_t moves;
    uint64_t moves_seen;
    uint64_t last_wait_ms;
    uint64_t exchanges;
    uint64_t unmatched;
    uint32_t client_count;
    uint32_t rule_count;
    uint32_t line_count;
    uint32_t idle_waits;
    uint32_t turns;
    uint32_t starts;
    uint32_t stop_after;
    int32_t code;
    bool running;
    bool stop_asked;
    bool stop_once;
    bool lock_held;
    bool lock_busy;
    bool port_in_use;
    bool settling;
    bool keys_port_in_use;
    bool pages_port_in_use;
    uint16_t keys_port;
    uint16_t pages_port;
    uint16_t line_port;
    hostsim_client clients[HOSTSIM_CLIENTS];
    _Alignas(16) unsigned char data_storage[HOSTSIM_DATA_BYTES + HOSTSIM_STORAGE_SLACK];
    _Alignas(16) unsigned char blob_storage[HOSTSIM_BLOB_BYTES + HOSTSIM_STORAGE_SLACK];
    _Alignas(16) unsigned char secret_storage[HOSTSIM_SECRET_BYTES + HOSTSIM_STORAGE_SLACK];
    _Alignas(16) unsigned char key_storage[HOSTSIM_KEY_BYTES + HOSTSIM_STORAGE_SLACK];
} hostsim;

__attribute__((warn_unused_result)) bool hostsim_init(hostsim *sim, const hostsim_config *config);
__attribute__((warn_unused_result)) int32_t hostsim_start(hostsim *sim);
__attribute__((warn_unused_result)) int32_t hostsim_turn(hostsim *sim);
__attribute__((warn_unused_result)) int32_t hostsim_run_for(hostsim *sim, uint64_t millis);
__attribute__((warn_unused_result)) int32_t hostsim_settle(hostsim *sim);
__attribute__((warn_unused_result)) int32_t hostsim_settle_calm(hostsim *sim);
__attribute__((warn_unused_result)) int32_t hostsim_settle_until(hostsim *sim, uint64_t until_ms);
__attribute__((warn_unused_result)) int32_t hostsim_stop(hostsim *sim);
void hostsim_crash(hostsim *sim);
__attribute__((warn_unused_result)) bool hostsim_running(const hostsim *sim);
void hostsim_advance(hostsim *sim, uint64_t millis);
__attribute__((warn_unused_result)) uint64_t hostsim_now(const hostsim *sim);
void hostsim_wall_set(hostsim *sim, int64_t utc_seconds);
__attribute__((warn_unused_result)) int64_t hostsim_wall_ms(const hostsim *sim);

__attribute__((warn_unused_result)) uint32_t hostsim_client_at(hostsim *sim, uint64_t at_ms, const void *bytes, uint32_t len);
__attribute__((warn_unused_result)) bool hostsim_client_more(hostsim *sim, uint32_t client, uint64_t at_ms, core_str_t bytes);
__attribute__((warn_unused_result)) bool hostsim_client_keys(hostsim *sim, uint32_t client);
__attribute__((warn_unused_result)) bool hostsim_client_pages(hostsim *sim, uint32_t client);
__attribute__((warn_unused_result)) bool hostsim_client_line(hostsim *sim, uint32_t client);
__attribute__((warn_unused_result)) bool hostsim_client_end(hostsim *sim, uint32_t client, uint64_t at_ms);
__attribute__((warn_unused_result)) bool hostsim_client_reset(hostsim *sim, uint32_t client, uint64_t at_ms);
__attribute__((warn_unused_result)) uint32_t hostsim_post(hostsim *sim, uint64_t at_ms, const hostsim_request *request);
__attribute__((warn_unused_result)) const hostsim_client *hostsim_client_of(const hostsim *sim, uint32_t client);
__attribute__((warn_unused_result)) core_str_t hostsim_answer_of(const hostsim *sim, uint32_t client);
__attribute__((warn_unused_result)) core_str_t hostsim_body_of(const hostsim *sim, uint32_t client);
__attribute__((warn_unused_result)) bool hostsim_settled(const hostsim *sim, uint32_t client);
__attribute__((warn_unused_result)) uint32_t hostsim_idle_waits(const hostsim *sim);
__attribute__((warn_unused_result)) const plis_sys_t *hostsim_listener_table(void);
__attribute__((warn_unused_result)) const plis_sys_t *hostsim_keys_table(void);
__attribute__((warn_unused_result)) const plis_sys_t *hostsim_pages_table(void);
__attribute__((warn_unused_result)) const plis_sys_t *hostsim_line_table(void);

__attribute__((warn_unused_result)) uint32_t hostsim_rule_add(hostsim *sim, const hostsim_answer *answer);
__attribute__((warn_unused_result)) uint32_t hostsim_rule_used(const hostsim *sim, uint32_t rule);
__attribute__((warn_unused_result)) uint64_t hostsim_exchanges(const hostsim *sim);
__attribute__((warn_unused_result)) uint64_t hostsim_unmatched(const hostsim *sim);
__attribute__((warn_unused_result)) const hostsim_exchange *hostsim_exchange_at(const hostsim *sim, uint32_t index);
void hostsim_watch_sent(hostsim *sim, hostsim_wire_copy *copy);
__attribute__((warn_unused_result)) bool hostsim_last_wire(const hostsim_wire_copy *copy, https_wire *wire);

__attribute__((warn_unused_result)) core_str_t hostsim_jwks(void);
__attribute__((warn_unused_result)) core_str_t hostsim_token(const char *name);
__attribute__((warn_unused_result)) core_str_t hostsim_setting(const char *name);
__attribute__((warn_unused_result)) core_str_t hostsim_issuer_host(void);
__attribute__((warn_unused_result)) uint32_t hostsim_serve_keys(hostsim *sim);

__attribute__((warn_unused_result)) uint32_t hostsim_said(const hostsim *sim, const char *text);
__attribute__((warn_unused_result)) const hostsim_line *hostsim_line_at(const hostsim *sim, uint32_t index);
__attribute__((warn_unused_result)) uint32_t hostsim_line_count(const hostsim *sim);

__attribute__((warn_unused_result)) ports_kfs_t hostsim_files(hostsim *sim, uint8_t place);
__attribute__((warn_unused_result)) bool hostsim_fault(hostsim *sim, uint8_t place, const simfs_fault_t *fault);
void hostsim_room(hostsim *sim, uint64_t free_bytes);
void hostsim_room_back(hostsim *sim);
__attribute__((warn_unused_result)) uint64_t hostsim_push_mark(const root_config *root);
__attribute__((warn_unused_result)) uint32_t hostsim_second(const hostsim *sim);
__attribute__((warn_unused_result)) bool hostsim_clock_gap(const hostsim *sim, const hostsim_probe *probes, uint16_t count, hostsim_gap *gap);
__attribute__((warn_unused_result)) const void *hostsim_state(const hostsim *sim, uint16_t system, const char *name, uint32_t *bytes);
__attribute__((warn_unused_result)) rawfile_rc hostsim_records(hostsim *sim, rawfile_visit_fn visit, void *context);
__attribute__((warn_unused_result)) evreplay_rc hostsim_replay(hostsim *sim, evreplay_report *report);

#endif
