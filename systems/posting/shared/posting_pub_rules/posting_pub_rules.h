#ifndef SYSTEMS_POSTING_SHARED_POSTING_PUB_RULES_POSTING_PUB_RULES_H
#define SYSTEMS_POSTING_SHARED_POSTING_PUB_RULES_POSTING_PUB_RULES_H

#include <stdint.h>

enum {
    POSTING_PUB_RULES_DUE_STATE = 1,
    POSTING_PUB_RULES_IN_FLIGHT_STATE = 2,
    POSTING_PUB_RULES_LIVE_STATE = 3,
    POSTING_PUB_RULES_FAILED_STATE = 4,
    POSTING_PUB_RULES_UNKNOWN_STATE = 5,
    POSTING_PUB_RULES_WAITS_PERSON_STATE = 6,
    POSTING_PUB_RULES_MODE_API = 1,
    POSTING_PUB_RULES_MODE_MANUAL = 2,
    POSTING_PUB_RULES_MODE_DESK = 3,
    POSTING_PUB_RULES_ACTOR_SYSTEM = 1,
    POSTING_PUB_RULES_ACTOR_PERSON = 2,
    POSTING_PUB_RULES_ACTOR_WORKER = 3,
    POSTING_PUB_RULES_WAIT_DESK_CONTENT = 5,
    POSTING_PUB_RULES_REJECTED_FULL = 1,
    POSTING_PUB_RULES_REJECTED_BAD_CHANNEL = 2,
    POSTING_PUB_RULES_REJECTED_TOO_LONG = 3,
    POSTING_PUB_RULES_REJECTED_BAD_TRANSITION = 6,
    POSTING_PUB_RULES_REJECTED_BAD_RULE = 7
};

typedef enum publications_reason {
    PUB_REASON_OK = 0,
    PUB_REASON_BAD_ARG = 1,
    PUB_REASON_BAD_ACTOR = 2,
    PUB_REASON_WORKER_FORBIDDEN = 3,
    PUB_REASON_BAD_TRANSITION = 4,
    PUB_REASON_UNKNOWN_LOCKED = 5,
    PUB_REASON_LIVE_TERMINAL = 6,
    PUB_REASON_NOT_RETRYABLE = 7,
    PUB_REASON_NOT_CONFIRMED = 8,
    PUB_REASON_MANUAL_MODE = 9,
    PUB_REASON_NOT_MANUAL = 10,
    PUB_REASON_BAD_CHANNEL = 11,
    PUB_REASON_CHANNEL_MISMATCH = 12,
    PUB_REASON_BAD_KEY = 13,
    PUB_REASON_NOT_FOUND = 14,
    PUB_REASON_FULL = 15,
    PUB_REASON_BAD_FIELD = 16,
    PUB_REASON_TOO_LONG = 17,
    PUB_REASON_DUPLICATE = 18,
    PUB_REASON_BAD_MODE = 19,
    PUB_REASON_BAD_ATTEMPT = 20,
    PUB_REASON_BAD_POST = 21,
    PUB_REASON_BAD_REVISION = 22,
    PUB_REASON_COUNT = 23
} publications_reason;

typedef struct publications_transition {
    uint8_t from_state;
    uint8_t to_state;
    uint8_t actor;
    uint8_t mode;
    uint8_t retryable;
    uint8_t confirmed;
    uint8_t reason;
    uint8_t is_change;
    uint8_t is_unsent;
} publications_transition;

__attribute__((warn_unused_result)) const char *publications_reason_text(publications_reason reason);
__attribute__((warn_unused_result)) uint8_t publications_catalog_reason(publications_reason reason);
__attribute__((warn_unused_result)) publications_reason publications_check_transition(const publications_transition *move);

#endif
