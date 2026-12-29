#ifndef LIB_EDGE_ACCESS_TESTS_ACCESS_DOOR_KIT_H
#define LIB_EDGE_ACCESS_TESTS_ACCESS_DOOR_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/edge/access/access_door.h"
#include "lib/edge/access/tests/edgekit.h"

enum {
    ACCESS_DOOR_ANA = 11,
    ACCESS_DOOR_BORIS = 12,
    ACCESS_DOOR_SESSION_ANA = 21,
    ACCESS_DOOR_SESSION_BORIS = 22,
    ACCESS_DOOR_KEY_ANA = 31,
    ACCESS_DOOR_KEY_BORIS = 32,
    ACCESS_DOOR_ROOM = 8192
};

typedef struct access_door_ask {
    const char *line;
    const char *token;
    const char *cookie;
    const char *origin;
    const char *site;
    const char *more;
    const char *body;
    bool local;
    bool shut;
} access_door_ask;

typedef struct access_door_world {
    passkeys_sessions sessions;
    people_members members;
    edge_door door;
    edge_local_table table;
    const char *address_ana;
    size_t address_bytes;
    size_t cut;
    int64_t now_utc;
    edgekit_variant variant;
    uint32_t asked;
    uint32_t used_calls;
    uint32_t used_session;
    uint8_t verbs;
    uint8_t mode;
} access_door_world;

extern const char access_door_ana[];
extern const char access_door_boris[];
extern const char access_door_cookie_ana[];
extern const char access_door_cookie_boris[];
extern const char access_door_local[];
extern const char access_door_second_origin[];

__attribute__((warn_unused_result)) int64_t access_door_now_us(void);
__attribute__((warn_unused_result)) int64_t access_door_day_us(void);
__attribute__((warn_unused_result)) access_door_world *access_door_fresh(void);
void access_door_local_named(access_door_world *world, const char *email);
__attribute__((warn_unused_result)) edge_rc access_door_send(const access_door_ask *ask, edgekit_outcome *outcome);
__attribute__((warn_unused_result)) bool access_door_same_shut(access_door_ask ask);
__attribute__((warn_unused_result)) bool access_door_frame_as_sent(void);
__attribute__((warn_unused_result)) bool access_door_is(core_str_t part, const char *wanted);

#endif
