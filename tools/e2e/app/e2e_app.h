#ifndef TOOLS_E2E_APP_E2E_APP_H
#define TOOLS_E2E_APP_E2E_APP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/simfs/simfs.h"
#include "tools/e2e/case/case.h"
#include "tools/e2e/outside/e2e_outside.h"

enum {
    E2E_REQUEST_BYTES = 2 * CASE_BYTES,
    E2E_TEXT_BYTES = HOSTSIM_ANSWER_BYTES + 64,
    E2E_JSON_BYTES = 8388608,
    E2E_ANSWERS = 8,
    E2E_ANSWER_BYTES = 131072,
    E2E_SECOND_MS = 1000,
    E2E_FILE_ROOM = 16777216,
    E2E_BLOB_STORE_BYTES = 201326592,
    E2E_KIT_DATA = 268435456,
    E2E_CREDENTIAL_BYTES = 8192,
    E2E_SETTLES_BYTES = 262144
};

typedef enum {
    E2E_OK = 0,
    E2E_E_ARG,
    E2E_E_OPEN,
    E2E_E_TOKEN,
    E2E_E_BODY,
    E2E_E_HOST,
    E2E_E_SETTLE,
    E2E_E_FULL
} e2e_rc;

typedef struct e2e_bodies {
    void *context;
    bool (*read)(void *context, core_str_t path, core_buf_t *into);
} e2e_bodies;

typedef struct e2e_asked {
    core_str_t service;
    core_str_t operation;
    core_str_t form;
} e2e_asked;

typedef bool (*e2e_serve_fn)(const e2e_asked *asked, core_buf_t *into);

typedef struct e2e_counts {
    uint32_t starts;
    uint32_t quiesced;
    uint32_t requests;
    uint32_t scripted;
    uint32_t stalls;
    uint32_t recycled;
    uint32_t kept;
    uint32_t outside;
    uint32_t unanswered;
} e2e_counts;

typedef struct e2e_answer {
    uint32_t rule;
    uint32_t status;
    uint32_t len;
    uint32_t reserved;
    char body[E2E_ANSWER_BYTES];
} e2e_answer;

enum { E2E_CRASH_PRINTS = 512 };

typedef struct e2e_crash {
    simfs_t *place;
    const char *service;
    char operation[E2E_OUTSIDE_OPERATION_BYTES];
    size_t operation_length;
    uint64_t die_at;
    uint64_t served_at;
    uint32_t served;
    uint32_t crashes;
    uint32_t printed;
    uint32_t repeats;
    uint32_t open_calls;
    uint32_t watched_repeats;
    uint64_t prints[E2E_CRASH_PRINTS];
} e2e_crash;

typedef struct e2e_settle {
    int64_t case_s;
    int64_t landed_s;
} e2e_settle;

typedef struct e2e_runner {
    hostsim sim;
    ports_kfs_t files;
    e2e_bodies bodies;
    e2e_counts counts;
    const case_file *file;
    int64_t case_now;
    uint32_t keys_rule;
    uint32_t answer_count;
    e2e_answer answers[E2E_ANSWERS];
    e2e_outside_setup outside;
    e2e_outside_queue outside_queue;
    core_buf_t *exchanges;
    e2e_serve_fn serve;
    uint32_t step_number;
    uint32_t queued_until;
    uint32_t settle_count;
    e2e_settle settle[CASE_STEPS];
    e2e_rc failure;
    char credentials[E2E_CREDENTIAL_BYTES];
    core_str_t given_credentials;
    hostsim_place blobs;
    e2e_crash crash;
    case_values values;
    core_arena_t arena;
    core_buf_t text;
    _Alignas(16) unsigned char json_memory[E2E_JSON_BYTES];
    char request[E2E_REQUEST_BYTES];
    char substituted[E2E_REQUEST_BYTES];
    char arguments[E2E_REQUEST_BYTES];
    char text_room[E2E_TEXT_BYTES];
} e2e_runner;

void e2e_prepare(e2e_runner *runner, ports_kfs_t files, e2e_bodies bodies);
bool e2e_outside(e2e_runner *runner, const e2e_outside_setup *setup, core_buf_t *exchanges);
bool e2e_outside_blobs(e2e_runner *runner, void *storage, size_t storage_bytes);
bool e2e_crash_place(e2e_runner *runner, simfs_t *place);
bool e2e_crash_watch(e2e_runner *runner, const char *service, core_str_t operation);
bool e2e_crash_arm(e2e_runner *runner, uint64_t die_at);
e2e_rc e2e_run(e2e_runner *runner, const case_file *file, core_buf_t *transcript);
bool e2e_place(e2e_runner *runner, core_str_t raw);
bool e2e_reply(core_str_t response, bool tool_call, core_arena_t *arena, core_buf_t *text);
const char *e2e_rc_text(e2e_rc result);
core_str_t e2e_file_name(void);
size_t e2e_disk_bytes(void);

#endif
