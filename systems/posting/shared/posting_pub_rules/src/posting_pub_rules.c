#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/shared/posting_pub_rules/posting_pub_rules.h"

static const char *const POSTING_PUB_RULES_REASON_TEXTS[PUB_REASON_COUNT] = {
    "", "invalid publication request", "actor is not allowed to perform this transition",
    "a worker cannot move a publication to due or waits for a person",
    "transition is not allowed from the current publication state",
    "an unknown publication moves only by read-back, escalation, or a person",
    "a live publication cannot leave the live state",
    "a non-retryable failed publication cannot be retried by the system",
    "the system can update a live publication only when confirmed",
    "a manual channel publication cannot enter in-flight",
    "only a manual channel publication moves directly from due to waits for a person",
    "channel is outside 1 to 16", "channel does not match the stored publication",
    "publication id does not match post, revision, and channel",
    "publication does not exist", "publications list is full",
    "field value is outside catalog bounds", "text tail exceeds catalog limit",
    "publication already exists for this post revision and channel",
    "publication mode is outside 1 to 3", "attempt count is outside catalog bounds",
    "post id is empty", "post revision must be at least 1"};
static const uint8_t POSTING_PUB_RULES_CATALOG_REASONS[PUB_REASON_COUNT] = {
    POSTING_PUB_RULES_REJECTED_BAD_TRANSITION, POSTING_PUB_RULES_REJECTED_BAD_RULE,
    POSTING_PUB_RULES_REJECTED_BAD_TRANSITION, POSTING_PUB_RULES_REJECTED_BAD_TRANSITION,
    POSTING_PUB_RULES_REJECTED_BAD_TRANSITION, POSTING_PUB_RULES_REJECTED_BAD_TRANSITION,
    POSTING_PUB_RULES_REJECTED_BAD_TRANSITION, POSTING_PUB_RULES_REJECTED_BAD_TRANSITION,
    POSTING_PUB_RULES_REJECTED_BAD_TRANSITION, POSTING_PUB_RULES_REJECTED_BAD_TRANSITION,
    POSTING_PUB_RULES_REJECTED_BAD_TRANSITION, POSTING_PUB_RULES_REJECTED_BAD_CHANNEL,
    POSTING_PUB_RULES_REJECTED_BAD_TRANSITION, POSTING_PUB_RULES_REJECTED_BAD_RULE,
    POSTING_PUB_RULES_REJECTED_BAD_TRANSITION, POSTING_PUB_RULES_REJECTED_FULL,
    POSTING_PUB_RULES_REJECTED_BAD_RULE, POSTING_PUB_RULES_REJECTED_TOO_LONG,
    POSTING_PUB_RULES_REJECTED_BAD_TRANSITION, POSTING_PUB_RULES_REJECTED_BAD_RULE,
    POSTING_PUB_RULES_REJECTED_BAD_RULE, POSTING_PUB_RULES_REJECTED_BAD_RULE,
    POSTING_PUB_RULES_REJECTED_BAD_RULE};

const char *publications_reason_text(publications_reason reason) {
    return (uint32_t)reason >= (uint32_t)PUB_REASON_COUNT ? "unknown publication refusal"
                                                           : POSTING_PUB_RULES_REASON_TEXTS[reason];
}

uint8_t publications_catalog_reason(publications_reason reason) {
    return (uint32_t)reason >= (uint32_t)PUB_REASON_COUNT ? POSTING_PUB_RULES_REJECTED_BAD_TRANSITION
                                                           : POSTING_PUB_RULES_CATALOG_REASONS[reason];
}

static bool actor_valid(uint8_t actor) {
    return actor >= POSTING_PUB_RULES_ACTOR_SYSTEM && actor <= POSTING_PUB_RULES_ACTOR_WORKER;
}

static publications_reason check_due_wait(const publications_transition *move) {
    if (move->actor != POSTING_PUB_RULES_ACTOR_SYSTEM) return PUB_REASON_BAD_ACTOR;
    if (move->mode == POSTING_PUB_RULES_MODE_MANUAL) return PUB_REASON_OK;
    if (move->mode == POSTING_PUB_RULES_MODE_DESK && move->reason == POSTING_PUB_RULES_WAIT_DESK_CONTENT) {
        return PUB_REASON_OK;
    }
    return PUB_REASON_NOT_MANUAL;
}

static publications_reason check_from_due(const publications_transition *move) {
    if (move->to_state == POSTING_PUB_RULES_IN_FLIGHT_STATE) {
        if (move->actor == POSTING_PUB_RULES_ACTOR_PERSON) return PUB_REASON_BAD_ACTOR;
        return move->mode == POSTING_PUB_RULES_MODE_MANUAL ? PUB_REASON_MANUAL_MODE : PUB_REASON_OK;
    }
    if (move->to_state == POSTING_PUB_RULES_WAITS_PERSON_STATE) return check_due_wait(move);
    if (move->to_state == POSTING_PUB_RULES_FAILED_STATE) {
        return move->actor == POSTING_PUB_RULES_ACTOR_WORKER ? PUB_REASON_BAD_ACTOR : PUB_REASON_OK;
    }
    return PUB_REASON_BAD_TRANSITION;
}

static publications_reason check_from_flight(const publications_transition *move) {
    bool valid_target = move->to_state == POSTING_PUB_RULES_LIVE_STATE ||
                        move->to_state == POSTING_PUB_RULES_FAILED_STATE ||
                        move->to_state == POSTING_PUB_RULES_UNKNOWN_STATE;
    if (move->to_state == POSTING_PUB_RULES_WAITS_PERSON_STATE) {
        if (move->actor != POSTING_PUB_RULES_ACTOR_SYSTEM) return PUB_REASON_BAD_ACTOR;
        return move->mode == POSTING_PUB_RULES_MODE_DESK ? PUB_REASON_OK : PUB_REASON_BAD_TRANSITION;
    }
    if (!valid_target) return PUB_REASON_BAD_TRANSITION;
    return move->actor == POSTING_PUB_RULES_ACTOR_PERSON ? PUB_REASON_BAD_ACTOR : PUB_REASON_OK;
}

static publications_reason check_from_live(const publications_transition *move) {
    if (move->to_state != POSTING_PUB_RULES_LIVE_STATE) return PUB_REASON_LIVE_TERMINAL;
    if (move->actor == POSTING_PUB_RULES_ACTOR_WORKER) return PUB_REASON_BAD_ACTOR;
    if (move->actor == POSTING_PUB_RULES_ACTOR_SYSTEM && move->confirmed != 1u) return PUB_REASON_NOT_CONFIRMED;
    return PUB_REASON_OK;
}

static publications_reason check_from_failed(const publications_transition *move) {
    if (move->to_state == POSTING_PUB_RULES_DUE_STATE) {
        return (move->actor == POSTING_PUB_RULES_ACTOR_SYSTEM && move->retryable != 1u) ? PUB_REASON_NOT_RETRYABLE
                                                                                         : PUB_REASON_OK;
    }
    if (move->to_state == POSTING_PUB_RULES_WAITS_PERSON_STATE) {
        return move->actor == POSTING_PUB_RULES_ACTOR_PERSON ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
    }
    if (move->to_state == POSTING_PUB_RULES_LIVE_STATE && move->actor == POSTING_PUB_RULES_ACTOR_PERSON &&
        move->mode == POSTING_PUB_RULES_MODE_API && (move->is_change | move->is_unsent) == 1u) return PUB_REASON_OK;
    return PUB_REASON_BAD_TRANSITION;
}

static publications_reason check_from_unknown(const publications_transition *move) {
    if (move->to_state == POSTING_PUB_RULES_LIVE_STATE || move->to_state == POSTING_PUB_RULES_FAILED_STATE) {
        return move->actor == POSTING_PUB_RULES_ACTOR_WORKER ? PUB_REASON_BAD_ACTOR : PUB_REASON_OK;
    }
    if (move->to_state == POSTING_PUB_RULES_WAITS_PERSON_STATE) {
        return move->actor == POSTING_PUB_RULES_ACTOR_SYSTEM ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
    }
    return PUB_REASON_UNKNOWN_LOCKED;
}

static publications_reason check_from_wait(const publications_transition *move) {
    bool valid_target = move->to_state == POSTING_PUB_RULES_LIVE_STATE ||
                        move->to_state == POSTING_PUB_RULES_FAILED_STATE ||
                        move->to_state == POSTING_PUB_RULES_DUE_STATE;
    if (!valid_target) return PUB_REASON_BAD_TRANSITION;
    return move->actor == POSTING_PUB_RULES_ACTOR_PERSON ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
}

static bool worker_blocked(uint8_t actor, uint8_t to_state) {
    return actor == POSTING_PUB_RULES_ACTOR_WORKER &&
           (to_state == POSTING_PUB_RULES_DUE_STATE || to_state == POSTING_PUB_RULES_WAITS_PERSON_STATE);
}

static publications_reason check_by_origin(const publications_transition *move) {
    if (move->from_state == POSTING_PUB_RULES_DUE_STATE) return check_from_due(move);
    if (move->from_state == POSTING_PUB_RULES_IN_FLIGHT_STATE) return check_from_flight(move);
    if (move->from_state == POSTING_PUB_RULES_LIVE_STATE) return check_from_live(move);
    if (move->from_state == POSTING_PUB_RULES_FAILED_STATE) return check_from_failed(move);
    if (move->from_state == POSTING_PUB_RULES_UNKNOWN_STATE) return check_from_unknown(move);
    if (move->from_state == POSTING_PUB_RULES_WAITS_PERSON_STATE) return check_from_wait(move);
    return PUB_REASON_BAD_TRANSITION;
}

publications_reason publications_check_transition(const publications_transition *move) {
    if (move == NULL || !actor_valid(move->actor)) return PUB_REASON_BAD_ACTOR;
    if (worker_blocked(move->actor, move->to_state)) return PUB_REASON_WORKER_FORBIDDEN;
    if (move->from_state == 0) {
        if (move->to_state != POSTING_PUB_RULES_DUE_STATE) return PUB_REASON_BAD_TRANSITION;
        return move->actor == POSTING_PUB_RULES_ACTOR_SYSTEM ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
    }
    return check_by_origin(move);
}
