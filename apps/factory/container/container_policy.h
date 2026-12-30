#ifndef APPS_FACTORY_CONTAINER_CONTAINER_POLICY_H
#define APPS_FACTORY_CONTAINER_CONTAINER_POLICY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    CONTAINER_GUARDS = 7,
    CONTAINER_NETWORK_GUARD = 5,
    CONTAINER_RULES = 42,
    CONTAINER_PLACES = 8,
    CONTAINER_DENIED = 12
};

typedef enum { CONTAINER_EXACT = 0, CONTAINER_PREFIX } container_match;

typedef enum {
    CONTAINER_REQUIRED = 0,
    CONTAINER_ALLOWED,
    CONTAINER_NEVER,
    CONTAINER_HARVEST,
    CONTAINER_ONLINE,
    CONTAINER_OFFLINE,
    CONTAINER_WITH_LOGIN
} container_need;

typedef enum { CONTAINER_SHARED = 0, CONTAINER_KEY, CONTAINER_LOGIN, CONTAINER_WAY } container_use;

typedef enum {
    CONTAINER_POLICY_OK = 0,
    CONTAINER_POLICY_MALFORMED,
    CONTAINER_POLICY_NOT_RUN,
    CONTAINER_POLICY_UNKNOWN,
    CONTAINER_POLICY_FORBIDDEN,
    CONTAINER_POLICY_TWICE,
    CONTAINER_POLICY_MISSING,
    CONTAINER_POLICY_MOUNT,
    CONTAINER_POLICY_NO_IMAGE,
    CONTAINER_POLICY_SWAP,
    CONTAINER_POLICY_PLACE
} container_verdict;

typedef struct container_rule {
    const char *text;
    uint8_t match;
    uint8_t need;
} container_rule;

typedef struct container_place {
    const char *target;
    bool read_only;
    bool per_run;
    uint8_t use;
} container_place;

extern const char *const container_guards[CONTAINER_GUARDS];
extern const container_rule container_rules[CONTAINER_RULES];
extern const container_place container_places[CONTAINER_PLACES];
extern const char container_offline[];
extern const char container_login_disk[];
extern const char container_no_core[];
__attribute__((warn_unused_result)) bool container_place_private(const char *target);
__attribute__((warn_unused_result)) bool container_source_allowed(const char *source);
extern const char *const container_denied[CONTAINER_DENIED];

__attribute__((warn_unused_result)) container_verdict container_policy_check(const char *bytes, size_t len, uint64_t run_id, uint8_t place);
__attribute__((warn_unused_result)) container_verdict container_policy_check_harvest(const char *bytes, size_t len, uint64_t run_id);

#endif
