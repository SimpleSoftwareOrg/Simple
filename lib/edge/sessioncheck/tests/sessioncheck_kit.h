#ifndef LIB_EDGE_SESSIONCHECK_TESTS_SESSIONCHECK_KIT_H
#define LIB_EDGE_SESSIONCHECK_TESTS_SESSIONCHECK_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/edge/sessioncheck/sessioncheck.h"

extern const char sessioncheck_kit_origin[];
extern const char sessioncheck_kit_signs_anna[];
extern const char sessioncheck_kit_signs_boris[];

enum {
    SESSIONCHECK_KIT_ROOM = 320,
    SESSIONCHECK_KIT_ANNA = 11,
    SESSIONCHECK_KIT_BORIS = 12,
    SESSIONCHECK_KIT_SESSION_ANNA = 21,
    SESSIONCHECK_KIT_SESSION_BORIS = 22,
    SESSIONCHECK_KIT_KEY_ANNA = 31,
    SESSIONCHECK_KIT_KEY_BORIS = 32,
    SESSIONCHECK_KIT_SEAL_VERSION = 3
};

typedef struct sessioncheck_kit_world {
    passkeys_sessions sessions;
    people_members members;
    sessioncheck_setup setup;
    sessioncheck_request request;
    sessioncheck_person person;
    char cookie[SESSIONCHECK_KIT_ROOM];
    uint32_t used_calls;
    uint32_t used_session;
    bool moves_end;
} sessioncheck_kit_world;

__attribute__((warn_unused_result)) int64_t sessioncheck_kit_now(void);
__attribute__((warn_unused_result)) int64_t sessioncheck_kit_day(void);
__attribute__((warn_unused_result)) sessioncheck_kit_world *sessioncheck_kit_fresh(void);
__attribute__((warn_unused_result)) sessioncheck_field sessioncheck_kit_field(const char *text);
__attribute__((warn_unused_result)) size_t sessioncheck_kit_fill(const char *pattern, char room[SESSIONCHECK_KIT_ROOM]);
__attribute__((warn_unused_result)) bool sessioncheck_kit_reads(sessioncheck_kit_world *world, const char *cookie);
__attribute__((warn_unused_result)) bool sessioncheck_kit_writes(sessioncheck_kit_world *world, const char *origin, const char *fetch_site);
__attribute__((warn_unused_result)) bool sessioncheck_kit_nobody(const sessioncheck_kit_world *world);

#endif
