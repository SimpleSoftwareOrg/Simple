#ifndef LIB_EDGE_SESSIONCHECK_SESSIONCHECK_H
#define LIB_EDGE_SESSIONCHECK_SESSIONCHECK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"

enum { SESSIONCHECK_TOKEN_SIGNS = 43, SESSIONCHECK_LIFE_DAYS = 30 };

typedef void (*sessioncheck_used_fn)(void *context, uint32_t session);

typedef struct sessioncheck_setup {
    const passkeys_sessions *sessions;
    const people_members *members;
    core_str_t origin;
    sessioncheck_used_fn used;
    void *used_context;
} sessioncheck_setup;

typedef struct sessioncheck_field {
    core_str_t value;
    uint32_t count;
} sessioncheck_field;

typedef struct sessioncheck_request {
    sessioncheck_field cookie;
    sessioncheck_field origin;
    sessioncheck_field fetch_site;
    int64_t now_us;
    bool now_known;
    bool reading;
    uint8_t reserved[6];
} sessioncheck_request;

typedef struct sessioncheck_person {
    const people_person *member;
    core_str_t address;
    uint32_t person;
    uint32_t session;
    uint32_t key;
    uint8_t kind;
    uint8_t reserved[3];
} sessioncheck_person;

__attribute__((warn_unused_result)) bool sessioncheck_run(const sessioncheck_setup *setup, const sessioncheck_request *request,
                                                          sessioncheck_person *person);

void sessioncheck_wipe(unsigned char *bytes, size_t len);

#endif
