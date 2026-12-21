#include <stdbool.h>
#include <stdint.h>
#include "systems/posting/editorial/publications/src/publications_glue.h"

_Static_assert(POSTING_PUB_RULES_DUE_STATE == EDITORIAL_PUB_DUE_STATE &&
               POSTING_PUB_RULES_IN_FLIGHT_STATE == EDITORIAL_PUB_IN_FLIGHT_STATE &&
               POSTING_PUB_RULES_LIVE_STATE == EDITORIAL_PUB_LIVE_STATE &&
               POSTING_PUB_RULES_FAILED_STATE == EDITORIAL_PUB_FAILED_STATE &&
               POSTING_PUB_RULES_UNKNOWN_STATE == EDITORIAL_PUB_UNKNOWN_STATE &&
               POSTING_PUB_RULES_WAITS_PERSON_STATE == EDITORIAL_PUB_WAITS_PERSON_STATE,
               "shared publication states match the catalog");
_Static_assert(POSTING_PUB_RULES_MODE_API == EDITORIAL_MODE_API &&
               POSTING_PUB_RULES_MODE_MANUAL == EDITORIAL_MODE_MANUAL &&
               POSTING_PUB_RULES_MODE_DESK == EDITORIAL_MODE_DESK &&
               POSTING_PUB_RULES_ACTOR_SYSTEM == EDITORIAL_PUB_ACTOR_SYSTEM &&
               POSTING_PUB_RULES_ACTOR_PERSON == EDITORIAL_PUB_ACTOR_PERSON &&
               POSTING_PUB_RULES_ACTOR_WORKER == EDITORIAL_PUB_ACTOR_WORKER,
               "shared publication modes and actors match the catalog");
_Static_assert(POSTING_PUB_RULES_WAIT_DESK_CONTENT == EDITORIAL_WAIT_DESK_CONTENT &&
               POSTING_PUB_RULES_REJECTED_FULL == EDITORIAL_REJECTED_FULL &&
               POSTING_PUB_RULES_REJECTED_BAD_CHANNEL == EDITORIAL_REJECTED_BAD_CHANNEL &&
               POSTING_PUB_RULES_REJECTED_TOO_LONG == EDITORIAL_REJECTED_TOO_LONG &&
               POSTING_PUB_RULES_REJECTED_BAD_TRANSITION == EDITORIAL_REJECTED_BAD_TRANSITION &&
               POSTING_PUB_RULES_REJECTED_BAD_RULE == EDITORIAL_REJECTED_BAD_RULE,
               "shared publication wait and rejected codes match the catalog");
_Static_assert(POSTING_PUB_DERIVE_ID_BYTES == EDITORIAL_ID_BYTES && POSTING_PUB_DERIVE_CHANNELS_MAX == EDITORIAL_CHANNELS_MAX &&
               POSTING_PUB_DERIVE_REMOTE_ID_MAX == EDITORIAL_REMOTE_ID_MAX && POSTING_PUB_DERIVE_URL_MAX == EDITORIAL_URL_MAX &&
               POSTING_PUB_DERIVE_CAP == PUBLICATIONS_CAP && POSTING_PUB_DERIVE_INDEX_SLOTS == PUBLICATIONS_INDEX_SLOTS &&
               POSTING_PUB_DERIVE_LIVE_TAIL_MAX == EDITORIAL_LIVE_TAIL_MAX && POSTING_PUB_DERIVE_PUB_LIVE_BYTES == EDITORIAL_PUB_LIVE_BYTES &&
               POSTING_PUB_DERIVE_NO_CLASS == PUBLICATIONS_NO_CLASS && POSTING_PUB_DERIVE_NO_SLOT == PUBLICATIONS_NO_SLOT,
               "shared publication derive ids, bounds and capacities match the catalog and module");
_Static_assert(POSTING_PUB_DERIVE_DUE_STATE == EDITORIAL_PUB_DUE_STATE && POSTING_PUB_DERIVE_IN_FLIGHT_STATE == EDITORIAL_PUB_IN_FLIGHT_STATE &&
               POSTING_PUB_DERIVE_LIVE_STATE == EDITORIAL_PUB_LIVE_STATE && POSTING_PUB_DERIVE_FAILED_STATE == EDITORIAL_PUB_FAILED_STATE &&
               POSTING_PUB_DERIVE_UNKNOWN_STATE == EDITORIAL_PUB_UNKNOWN_STATE &&
               POSTING_PUB_DERIVE_WAITS_PERSON_STATE == EDITORIAL_PUB_WAITS_PERSON_STATE && POSTING_PUB_DERIVE_MODE_MANUAL == EDITORIAL_MODE_MANUAL &&
               POSTING_PUB_DERIVE_MODE_DESK == EDITORIAL_MODE_DESK && POSTING_PUB_DERIVE_FLIGHT_ACTOR_SYSTEM == EDITORIAL_FLIGHT_ACTOR_SYSTEM &&
               POSTING_PUB_DERIVE_FLIGHT_ACTOR_WORKER == EDITORIAL_FLIGHT_ACTOR_WORKER &&
               POSTING_PUB_DERIVE_PUB_ACTOR_SYSTEM == EDITORIAL_PUB_ACTOR_SYSTEM && POSTING_PUB_DERIVE_PUB_ACTOR_WORKER == EDITORIAL_PUB_ACTOR_WORKER &&
               POSTING_PUB_DERIVE_WAIT_DESK_CONTENT == EDITORIAL_WAIT_DESK_CONTENT,
               "shared publication derive states, modes and actors match the catalog");
static publications_reason check_channel_and_actor(uint8_t channel, uint8_t actor) {
    if (channel == 0 || channel > EDITORIAL_CHANNELS_MAX) return PUB_REASON_BAD_CHANNEL;
    return (actor >= EDITORIAL_PUB_ACTOR_SYSTEM && actor <= EDITORIAL_PUB_ACTOR_WORKER) ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
}
publications_reason publications_check_due_fields(const editorial_pub_due *event) {
    if (event == NULL) return PUB_REASON_BAD_ARG;
    if (publications_all_zero(event->post_id, EDITORIAL_ID_BYTES)) return PUB_REASON_BAD_POST;
    if (event->revision == 0) return PUB_REASON_BAD_REVISION;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return PUB_REASON_BAD_CHANNEL;
    if (event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) return PUB_REASON_BAD_MODE;
    return event->attempt > EDITORIAL_ATTEMPTS_MAX ? PUB_REASON_BAD_ATTEMPT : PUB_REASON_OK;
}
publications_reason publications_check_flight_fields(const editorial_pub_in_flight *event) {
    if (event == NULL) return PUB_REASON_BAD_ARG;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return PUB_REASON_BAD_CHANNEL;
    if (event->attempt == 0 || event->attempt > EDITORIAL_ATTEMPTS_MAX) return PUB_REASON_BAD_ATTEMPT;
    return (event->actor < EDITORIAL_FLIGHT_ACTOR_SYSTEM || event->actor > EDITORIAL_FLIGHT_ACTOR_WORKER) ? PUB_REASON_BAD_ACTOR : PUB_REASON_OK;
}
publications_reason publications_check_live_fields(const editorial_pub_live *event, uint32_t tail_bytes) {
    publications_reason head_check;
    uint32_t sum;
    if (event == NULL) return PUB_REASON_BAD_ARG;
    head_check = check_channel_and_actor(event->channel, event->actor);
    if (head_check != PUB_REASON_OK) return head_check;
    if (event->confirmed > 1u || !publications_all_zero(event->reserved, sizeof event->reserved)) return PUB_REASON_BAD_FIELD;
    if (event->remote_id_bytes > EDITORIAL_REMOTE_ID_MAX || event->url_bytes > EDITORIAL_URL_MAX) return PUB_REASON_TOO_LONG;
    sum = (uint32_t)event->remote_id_bytes + (uint32_t)event->url_bytes;
    return sum > EDITORIAL_LIVE_TAIL_MAX || sum != tail_bytes ? PUB_REASON_TOO_LONG : PUB_REASON_OK;
}
publications_reason publications_check_failed_fields(const editorial_pub_failed *event, uint32_t tail_bytes) {
    publications_reason head_check;
    if (event == NULL) return PUB_REASON_BAD_ARG;
    head_check = check_channel_and_actor(event->channel, event->actor);
    if (head_check != PUB_REASON_OK) return head_check;
    if (event->http_status > EDITORIAL_HTTP_STATUS_MAX || event->outcome > EDITORIAL_OUTCOME_MAX) return PUB_REASON_BAD_FIELD;
    if (event->retryable > 1u || !publications_all_zero(event->reserved, sizeof event->reserved)) return PUB_REASON_BAD_FIELD;
    return event->error_bytes > EDITORIAL_ERROR_MAX || event->error_bytes != tail_bytes ? PUB_REASON_TOO_LONG : PUB_REASON_OK;
}
publications_reason publications_check_unknown_fields(const editorial_pub_unknown *event) {
    if (event == NULL) return PUB_REASON_BAD_ARG;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return PUB_REASON_BAD_CHANNEL;
    if (event->http_status > EDITORIAL_HTTP_STATUS_MAX || event->checks_done > EDITORIAL_CHECKS_MAX ||
        event->reason < EDITORIAL_UNKNOWN_RESTART || event->reason > EDITORIAL_UNKNOWN_LEASE_EXPIRED ||
        !publications_all_zero(event->reserved, sizeof event->reserved)) return PUB_REASON_BAD_FIELD;
    return PUB_REASON_OK;
}
publications_reason publications_check_wait_fields(const editorial_pub_waits_person *event, uint32_t tail_bytes) {
    if (event == NULL) return PUB_REASON_BAD_ARG;
    if (event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return PUB_REASON_BAD_CHANNEL;
    if (event->reason < EDITORIAL_WAIT_MANUAL || event->reason > EDITORIAL_WAIT_DESK_CONTENT ||
        !publications_all_zero(event->reserved, sizeof event->reserved)) return PUB_REASON_BAD_FIELD;
    return (event->note_bytes > EDITORIAL_NOTE_MAX || event->note_bytes != tail_bytes) ? PUB_REASON_TOO_LONG : PUB_REASON_OK;
}
