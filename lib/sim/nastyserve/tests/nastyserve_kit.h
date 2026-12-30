#ifndef LIB_SIM_NASTYSERVE_TESTS_NASTYSERVE_KIT_H
#define LIB_SIM_NASTYSERVE_TESTS_NASTYSERVE_KIT_H

#include "lib/sim/nastyserve/nastyserve.h"

enum { NASTYKIT_ROOM = 70000, NASTYKIT_BUDGET_MS = 10000, NASTYKIT_START_MS = 1000 };

#define NASTYKIT_SHOP "shop.example"
#define NASTYKIT_BANK "bank.example"

typedef struct nastykit_service {
    core_str_t answer;
    uint32_t done;
    uint16_t status;
    https_outcome outcome;
    bool echoes;
} nastykit_service;

typedef struct nastykit_got {
    https_outcome outcome;
    https_reply reply;
    core_str_t body;
} nastykit_got;

typedef struct nastykit_ask {
    const char *method;
    const char *host;
    const char *path;
    const char *body;
    size_t capacity;
} nastykit_ask;

extern nastyserve nastykit_nasty;
extern simclock_t nastykit_clock;
extern nastykit_service nastykit_shop;
extern nastykit_service nastykit_bank;
extern const nastyserve_fake nastykit_fakes[2];
extern const char NASTYKIT_ANSWER[];

__attribute__((warn_unused_result)) https_outcome nastykit_serve(void *context, const https_exchange *call, https_reply *reply);
__attribute__((warn_unused_result)) bool nastykit_knows(void *context, const https_wire *wire);
void nastykit_services_reset(void);

__attribute__((warn_unused_result)) nastyserve_config nastykit_config(const nastyserve_order *orders, uint32_t count);
__attribute__((warn_unused_result)) bool nastykit_open(const nastyserve_order *orders, uint32_t count);
__attribute__((warn_unused_result)) nastykit_got nastykit_send(const nastykit_ask *ask);
__attribute__((warn_unused_result)) nastykit_got nastykit_order(const char *body);
__attribute__((warn_unused_result)) nastykit_got nastykit_spoiled(nastyserve_kind kind, uint32_t value, const char *answer);
__attribute__((warn_unused_result)) bool nastykit_body_is(const nastykit_got *got, const char *text);
__attribute__((warn_unused_result)) bool nastykit_is_json(core_str_t text);

#endif
