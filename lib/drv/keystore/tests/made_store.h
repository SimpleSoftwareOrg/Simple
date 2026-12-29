#ifndef LIB_DRV_KEYSTORE_TESTS_MADE_STORE_H
#define LIB_DRV_KEYSTORE_TESTS_MADE_STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/io/posix_unix/posix_unix.h"
#include "lib/sim/simclock/simclock.h"

enum { MADE_ENTRIES = 3, MADE_ASK_BYTES = 4096, MADE_ANSWER_BYTES = 400000, MADE_NOTE_BYTES = 40000, MADE_TOKEN_BYTES = 160 };

typedef enum made_kind { MADE_SEAL = 0, MADE_LOGIN, MADE_VERSION, MADE_VALUE, MADE_KINDS } made_kind;

typedef enum made_fault {
    MADE_WELL = 0,
    MADE_SILENT,
    MADE_CUT_HEAD,
    MADE_CUT_BODY,
    MADE_CLOSED,
    MADE_TOO_LONG,
    MADE_NOT_JSON,
    MADE_NOT_HTTP,
    MADE_FAILS_500,
    MADE_ANSWERS_503,
    MADE_REFUSES_403,
    MADE_DRIPS,
    MADE_TRICKLES,
    MADE_READ_BREAKS,
    MADE_FAULTS
} made_fault;

typedef struct made_entry {
    const char *path;
    const char *value;
    uint32_t version;
    bool there;
    bool deleted;
    bool refused;
} made_entry;

typedef struct made_store {
    simclock_t *clock;
    bool down;
    bool sealed;
    bool refuses_login;
    bool notes;
    bool chunked;
    bool interrupts;
    bool no_socket;
    const char *token;
    uint32_t slow_ms;
    uint32_t steps;
    uint32_t piece;
    uint32_t naps;
    made_kind fault_at;
    made_fault fault;
    made_entry entries[MADE_ENTRIES];
    uint32_t asked[MADE_KINDS];
    uint32_t open;
    uint32_t bad_asks;
    size_t ask_len;
    size_t answer_len;
    size_t answer_sent;
    uint32_t napped;
    bool answers;
    bool dripped;
    bool cut_send;
    bool cut_recv;
    bool cut_wait;
    uint64_t ready_ms;
    made_fault now;
    char ask[MADE_ASK_BYTES];
    char answer[MADE_ANSWER_BYTES];
} made_store;

extern const punix_sys_t made_sys;
extern const char made_role[];
extern const char made_secret[];
extern const char made_token[MADE_TOKEN_BYTES];

void made_store_init(made_store *made, simclock_t *clock);

#endif
