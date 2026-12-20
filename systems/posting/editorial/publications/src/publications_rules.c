#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/publications/src/publications_glue.h"

static const char *const REASON_TEXTS[PUB_REASON_COUNT] = {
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
    "post id is empty", "post revision must be at least 1",
};

static const uint8_t CATALOG_REASONS[PUB_REASON_COUNT] = {
    EDITORIAL_REJECTED_BAD_TRANSITION, EDITORIAL_REJECTED_BAD_RULE,
    EDITORIAL_REJECTED_BAD_TRANSITION, EDITORIAL_REJECTED_BAD_TRANSITION,
    EDITORIAL_REJECTED_BAD_TRANSITION, EDITORIAL_REJECTED_BAD_TRANSITION,
    EDITORIAL_REJECTED_BAD_TRANSITION, EDITORIAL_REJECTED_BAD_TRANSITION,
    EDITORIAL_REJECTED_BAD_TRANSITION, EDITORIAL_REJECTED_BAD_TRANSITION,
    EDITORIAL_REJECTED_BAD_TRANSITION, EDITORIAL_REJECTED_BAD_CHANNEL,
    EDITORIAL_REJECTED_BAD_TRANSITION, EDITORIAL_REJECTED_BAD_RULE,
    EDITORIAL_REJECTED_BAD_TRANSITION, EDITORIAL_REJECTED_FULL,
    EDITORIAL_REJECTED_BAD_RULE, EDITORIAL_REJECTED_TOO_LONG,
    EDITORIAL_REJECTED_BAD_TRANSITION, EDITORIAL_REJECTED_BAD_RULE,
    EDITORIAL_REJECTED_BAD_RULE, EDITORIAL_REJECTED_BAD_RULE,
    EDITORIAL_REJECTED_BAD_RULE,
};

const char *publications_reason_text(publications_reason reason) {
    if ((uint32_t)reason >= (uint32_t)PUB_REASON_COUNT) return "unknown publication refusal";
    return REASON_TEXTS[reason];
}

uint8_t publications_catalog_reason(publications_reason reason) {
    if ((uint32_t)reason >= (uint32_t)PUB_REASON_COUNT) return EDITORIAL_REJECTED_BAD_TRANSITION;
    return CATALOG_REASONS[reason];
}

static bool actor_valid(uint8_t actor) {
    return actor >= EDITORIAL_PUB_ACTOR_SYSTEM && actor <= EDITORIAL_PUB_ACTOR_WORKER;
}

static publications_reason check_from_due(const publications_transition *move) {
    if (move->to_state == EDITORIAL_PUB_IN_FLIGHT_STATE) {
        if (move->actor == EDITORIAL_PUB_ACTOR_PERSON) return PUB_REASON_BAD_ACTOR;
        return move->mode == EDITORIAL_MODE_MANUAL ? PUB_REASON_MANUAL_MODE : PUB_REASON_OK;
    }
    if (move->to_state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        if (move->actor != EDITORIAL_PUB_ACTOR_SYSTEM) return PUB_REASON_BAD_ACTOR;
        return move->mode == EDITORIAL_MODE_MANUAL ? PUB_REASON_OK : PUB_REASON_NOT_MANUAL;
    }
    if (move->to_state == EDITORIAL_PUB_FAILED_STATE) {
        return move->actor == EDITORIAL_PUB_ACTOR_WORKER ? PUB_REASON_BAD_ACTOR : PUB_REASON_OK;
    }
    return PUB_REASON_BAD_TRANSITION;
}

static publications_reason check_from_flight(const publications_transition *move) {
    if (move->to_state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        if (move->actor != EDITORIAL_PUB_ACTOR_SYSTEM) return PUB_REASON_BAD_ACTOR;
        return move->mode == EDITORIAL_MODE_DESK ? PUB_REASON_OK : PUB_REASON_BAD_TRANSITION;
    }
    bool valid_target = move->to_state == EDITORIAL_PUB_LIVE_STATE || move->to_state == EDITORIAL_PUB_FAILED_STATE ||
                        move->to_state == EDITORIAL_PUB_UNKNOWN_STATE;
    if (!valid_target) return PUB_REASON_BAD_TRANSITION;
    return move->actor == EDITORIAL_PUB_ACTOR_PERSON ? PUB_REASON_BAD_ACTOR : PUB_REASON_OK;
}

static publications_reason check_from_live(const publications_transition *move) {
    if (move->to_state != EDITORIAL_PUB_LIVE_STATE) return PUB_REASON_LIVE_TERMINAL;
    if (move->actor == EDITORIAL_PUB_ACTOR_WORKER) return PUB_REASON_BAD_ACTOR;
    if (move->actor == EDITORIAL_PUB_ACTOR_SYSTEM && move->confirmed != 1u) return PUB_REASON_NOT_CONFIRMED;
    return PUB_REASON_OK;
}

static publications_reason check_from_failed(const publications_transition *move) {
    if (move->to_state == EDITORIAL_PUB_DUE_STATE) {
        if (move->actor == EDITORIAL_PUB_ACTOR_SYSTEM && move->retryable != 1u) return PUB_REASON_NOT_RETRYABLE;
        return PUB_REASON_OK;
    }
    if (move->to_state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        return move->actor == EDITORIAL_PUB_ACTOR_PERSON ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
    }
    return PUB_REASON_BAD_TRANSITION;
}

static publications_reason check_from_unknown(const publications_transition *move) {
    if (move->to_state == EDITORIAL_PUB_LIVE_STATE || move->to_state == EDITORIAL_PUB_FAILED_STATE) {
        return move->actor == EDITORIAL_PUB_ACTOR_WORKER ? PUB_REASON_BAD_ACTOR : PUB_REASON_OK;
    }
    if (move->to_state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        return move->actor == EDITORIAL_PUB_ACTOR_SYSTEM ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
    }
    return PUB_REASON_UNKNOWN_LOCKED;
}

static publications_reason check_from_wait(const publications_transition *move) {
    bool valid_target = move->to_state == EDITORIAL_PUB_LIVE_STATE || move->to_state == EDITORIAL_PUB_FAILED_STATE ||
                        move->to_state == EDITORIAL_PUB_DUE_STATE;
    if (!valid_target) return PUB_REASON_BAD_TRANSITION;
    return move->actor == EDITORIAL_PUB_ACTOR_PERSON ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
}

static bool worker_blocked(uint8_t actor, uint8_t to_state) {
    if (actor != EDITORIAL_PUB_ACTOR_WORKER) return false;
    return to_state == EDITORIAL_PUB_DUE_STATE || to_state == EDITORIAL_PUB_WAITS_PERSON_STATE;
}

static publications_reason check_by_origin(const publications_transition *move) {
    if (move->from_state == EDITORIAL_PUB_DUE_STATE) return check_from_due(move);
    if (move->from_state == EDITORIAL_PUB_IN_FLIGHT_STATE) return check_from_flight(move);
    if (move->from_state == EDITORIAL_PUB_LIVE_STATE) return check_from_live(move);
    if (move->from_state == EDITORIAL_PUB_FAILED_STATE) return check_from_failed(move);
    if (move->from_state == EDITORIAL_PUB_UNKNOWN_STATE) return check_from_unknown(move);
    if (move->from_state == EDITORIAL_PUB_WAITS_PERSON_STATE) return check_from_wait(move);
    return PUB_REASON_BAD_TRANSITION;
}

publications_reason publications_check_transition(const publications_transition *move) {
    if (move == NULL || !actor_valid(move->actor)) return PUB_REASON_BAD_ACTOR;
    if (worker_blocked(move->actor, move->to_state)) return PUB_REASON_WORKER_FORBIDDEN;
    if (move->from_state == 0) {
        if (move->to_state != EDITORIAL_PUB_DUE_STATE) return PUB_REASON_BAD_TRANSITION;
        return move->actor == EDITORIAL_PUB_ACTOR_SYSTEM ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
    }
    return check_by_origin(move);
}

static publications_reason check_channel_and_actor(uint8_t channel, uint8_t actor) {
    if (channel == 0 || channel > EDITORIAL_CHANNELS_MAX) return PUB_REASON_BAD_CHANNEL;
    if (!actor_valid(actor)) return PUB_REASON_BAD_ACTOR;
    return PUB_REASON_OK;
}

publications_reason publications_check_due_fields(const editorial_pub_due *event) {
    if (event == NULL) return PUB_REASON_BAD_ARG;
    if (publications_all_zero(event->post_id, EDITORIAL_ID_BYTES)) return PUB_REASON_BAD_POST;
    if (event->revision == 0) return PUB_REASON_BAD_REVISION;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return PUB_REASON_BAD_CHANNEL;
    if (event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) return PUB_REASON_BAD_MODE;
    if (event->attempt > EDITORIAL_ATTEMPTS_MAX) return PUB_REASON_BAD_ATTEMPT;
    return PUB_REASON_OK;
}

publications_reason publications_check_flight_fields(const editorial_pub_in_flight *event) {
    if (event == NULL) return PUB_REASON_BAD_ARG;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return PUB_REASON_BAD_CHANNEL;
    if (event->attempt == 0 || event->attempt > EDITORIAL_ATTEMPTS_MAX) return PUB_REASON_BAD_ATTEMPT;
    if (event->actor < EDITORIAL_FLIGHT_ACTOR_SYSTEM || event->actor > EDITORIAL_FLIGHT_ACTOR_WORKER) {
        return PUB_REASON_BAD_ACTOR;
    }
    return PUB_REASON_OK;
}

publications_reason publications_check_live_fields(const editorial_pub_live *event, uint32_t tail_bytes) {
    publications_reason head_check;
    uint32_t sum;
    if (event == NULL) return PUB_REASON_BAD_ARG;
    head_check = check_channel_and_actor(event->channel, event->actor);
    if (head_check != PUB_REASON_OK) return head_check;
    if (event->confirmed > 1u || !publications_all_zero(event->reserved, sizeof event->reserved)) {
        return PUB_REASON_BAD_FIELD;
    }
    if (event->remote_id_bytes > EDITORIAL_REMOTE_ID_MAX || event->url_bytes > EDITORIAL_URL_MAX) {
        return PUB_REASON_TOO_LONG;
    }
    sum = (uint32_t)event->remote_id_bytes + (uint32_t)event->url_bytes;
    return sum > EDITORIAL_LIVE_TAIL_MAX || sum != tail_bytes ? PUB_REASON_TOO_LONG : PUB_REASON_OK;
}

publications_reason publications_check_failed_fields(const editorial_pub_failed *event, uint32_t tail_bytes) {
    publications_reason head_check;
    if (event == NULL) return PUB_REASON_BAD_ARG;
    head_check = check_channel_and_actor(event->channel, event->actor);
    if (head_check != PUB_REASON_OK) return head_check;
    if (event->http_status > EDITORIAL_HTTP_STATUS_MAX || event->outcome > EDITORIAL_OUTCOME_MAX) {
        return PUB_REASON_BAD_FIELD;
    }
    if (event->retryable > 1u || !publications_all_zero(event->reserved, sizeof event->reserved)) {
        return PUB_REASON_BAD_FIELD;
    }
    return event->error_bytes > EDITORIAL_ERROR_MAX || event->error_bytes != tail_bytes ? PUB_REASON_TOO_LONG : PUB_REASON_OK;
}

publications_reason publications_check_unknown_fields(const editorial_pub_unknown *event) {
    if (event == NULL) return PUB_REASON_BAD_ARG;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return PUB_REASON_BAD_CHANNEL;
    if (event->http_status > EDITORIAL_HTTP_STATUS_MAX || event->checks_done > EDITORIAL_CHECKS_MAX ||
        event->reason < EDITORIAL_UNKNOWN_RESTART || event->reason > EDITORIAL_UNKNOWN_LEASE_EXPIRED ||
        !publications_all_zero(event->reserved, sizeof event->reserved)) {
        return PUB_REASON_BAD_FIELD;
    }
    return PUB_REASON_OK;
}

publications_reason publications_check_wait_fields(const editorial_pub_waits_person *event, uint32_t tail_bytes) {
    if (event == NULL) return PUB_REASON_BAD_ARG;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return PUB_REASON_BAD_CHANNEL;
    if (event->reason < EDITORIAL_WAIT_MANUAL || event->reason > EDITORIAL_WAIT_AUTH_FAILED ||
        !publications_all_zero(event->reserved, sizeof event->reserved)) {
        return PUB_REASON_BAD_FIELD;
    }
    if (event->note_bytes > EDITORIAL_NOTE_MAX || event->note_bytes != tail_bytes) return PUB_REASON_TOO_LONG;
    return PUB_REASON_OK;
}
