#ifndef LIB_SIM_ACCOUNTSIM_ACCOUNTSIM_H
#define LIB_SIM_ACCOUNTSIM_ACCOUNTSIM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/boxsim/boxsim.h"
#include "lib/sim/simrng/simrng.h"

enum {
    ACCOUNTSIM_ACCOUNTS = 16,
    ACCOUNTSIM_SESSIONS = 256,
    ACCOUNTSIM_TURNS = 64,
    ACCOUNTSIM_WINDOWS = 4,
    ACCOUNTSIM_MODELS = 4,
    ACCOUNTSIM_CERTAIN = 1000000,
    ACCOUNTSIM_WEIGHT_MOST = 1000000
};

static const uint64_t ACCOUNTSIM_NEVER = UINT64_MAX;
static const uint64_t ACCOUNTSIM_LENGTH_MOST_MS = 1099511627776u;
static const uint64_t ACCOUNTSIM_LIMIT_MOST = 1125899906842624u;

typedef enum { ACCOUNTSIM_READ = 0, ACCOUNTSIM_CACHED, ACCOUNTSIM_WRITTEN, ACCOUNTSIM_KINDS } accountsim_kind;

typedef enum { ACCOUNTSIM_FIXED = 0, ACCOUNTSIM_FIRST_USE } accountsim_begin;

typedef enum {
    ACCOUNTSIM_NOTHING = 0,
    ACCOUNTSIM_LIMIT,
    ACCOUNTSIM_TOO_MANY,
    ACCOUNTSIM_SERVICE_ERROR,
    ACCOUNTSIM_NO_ANSWER,
    ACCOUNTSIM_SIGN_IN,
    ACCOUNTSIM_NO_RESULT,
    ACCOUNTSIM_FAULTS,
    ACCOUNTSIM_WANTS_A_BOX = ACCOUNTSIM_FAULTS,
    ACCOUNTSIM_DONE
} accountsim_word;

typedef enum {
    ACCOUNTSIM_FREE = 0,
    ACCOUNTSIM_READY,
    ACCOUNTSIM_THINKS,
    ACCOUNTSIM_IN_A_COMMAND,
    ACCOUNTSIM_IN_A_BOX,
    ACCOUNTSIM_STANDS
} accountsim_state;

typedef enum { ACCOUNTSIM_OK = 0, ACCOUNTSIM_E_SESSION, ACCOUNTSIM_E_SCRIPT, ACCOUNTSIM_E_PLACE } accountsim_rc;

typedef struct accountsim_window {
    uint64_t length_ms;
    uint64_t phase_ms;
    uint64_t limit[ACCOUNTSIM_MODELS];
    uint32_t weight_milli[ACCOUNTSIM_KINDS];
    accountsim_begin begin;
} accountsim_window;

typedef struct accountsim_account {
    accountsim_window windows[ACCOUNTSIM_WINDOWS];
    uint32_t window_count;
    bool hides_reset;
} accountsim_account;

typedef struct accountsim_turn {
    uint32_t tokens[ACCOUNTSIM_KINDS];
    uint32_t again;
    uint32_t think_ms;
    uint32_t command_ms;
    accountsim_word fault;
    const boxsim_script *box;
} accountsim_turn;

typedef struct accountsim_script {
    const accountsim_turn *turns;
    uint32_t turn_count;
    uint32_t model;
    uint32_t chances[ACCOUNTSIM_FAULTS];
    uint32_t silent_ms;
    uint32_t limit_ms;
} accountsim_script;

typedef struct accountsim_place {
    uint64_t at_ms;
    uint32_t account;
    uint32_t machine;
    uint32_t turn;
} accountsim_place;

typedef struct accountsim_news {
    uint64_t at_ms;
    uint64_t back_ms;
    const boxsim_script *box;
    uint32_t session;
    uint32_t turn;
    uint32_t account;
    uint32_t machine;
    accountsim_word word;
} accountsim_news;

typedef struct accountsim_hooks_ops {
    void (*told)(void *context, const accountsim_news *news);
} accountsim_hooks_ops;

typedef struct accountsim_hooks {
    void *context;
    const accountsim_hooks_ops *ops;
} accountsim_hooks;

typedef struct accountsim_setup {
    const accountsim_account *accounts;
    uint32_t account_count;
    uint64_t seed;
    uint64_t now_ms;
    accountsim_hooks hooks;
} accountsim_setup;

typedef struct accountsim_level {
    uint64_t used_milli[ACCOUNTSIM_MODELS];
    uint64_t until_ms;
} accountsim_level;

typedef struct accountsim_session {
    const accountsim_script *script;
    uint64_t due_ms;
    uint64_t said;
    simrng_t random;
    accountsim_place place;
    accountsim_place read_at;
    accountsim_state state;
    accountsim_word word;
    uint32_t rounds;
    bool has_read;
} accountsim_session;

typedef struct accountsim {
    const accountsim_account *accounts;
    uint32_t account_count;
    uint64_t now_ms;
    accountsim_hooks hooks;
    simrng_t random;
    accountsim_level levels[ACCOUNTSIM_ACCOUNTS][ACCOUNTSIM_WINDOWS];
    accountsim_session sessions[ACCOUNTSIM_SESSIONS];
} accountsim;

__attribute__((warn_unused_result)) bool accountsim_init(accountsim *sim, const accountsim_setup *setup);
__attribute__((warn_unused_result)) accountsim_rc accountsim_start(accountsim *sim, uint32_t session, const accountsim_script *script,
                                                                   const accountsim_place *place);
__attribute__((warn_unused_result)) accountsim_rc accountsim_go_on(accountsim *sim, uint32_t session, const accountsim_place *place);
__attribute__((warn_unused_result)) bool accountsim_stop(accountsim *sim, uint32_t session);
__attribute__((warn_unused_result)) bool accountsim_box_ended(accountsim *sim, uint32_t session, uint64_t at_ms);
void accountsim_advance(accountsim *sim, uint64_t now_ms);
__attribute__((warn_unused_result)) uint64_t accountsim_next_ms(const accountsim *sim);
__attribute__((warn_unused_result)) accountsim_state accountsim_state_of(const accountsim *sim, uint32_t session);
__attribute__((warn_unused_result)) accountsim_level accountsim_look(const accountsim *sim, uint32_t account, uint32_t window);

#endif
