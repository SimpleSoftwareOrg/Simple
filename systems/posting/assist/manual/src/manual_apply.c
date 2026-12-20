#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/assist/manual/src/manual_internal.h"

static uint8_t check_open_scalars(const manual_open_req *request) {
    if (request->due.mode != EDITORIAL_MODE_MANUAL) return ASSIST_REJECTED_BAD_MODE;
    if (request->due.channel == 0 || request->due.channel > ASSIST_CHANNELS_MAX) return ASSIST_REJECTED_BAD_CHANNEL;
    if (request->due.revision == 0 || request->due.attempt > ASSIST_ATTEMPTS_MAX) return ASSIST_REJECTED_BAD_FIELD;
    return 0;
}

static uint8_t check_open_fields(const manual_open_req *request, uint8_t pub_id[ASSIST_ID_BYTES]) {
    uint8_t expected[ASSIST_ID_BYTES];
    uint8_t scalar = check_open_scalars(request);
    if (scalar != 0) return scalar;
    if (manual_all_zero(request->due.post_id, ASSIST_ID_BYTES) ||
        manual_all_zero(request->approval_hash, ASSIST_HASH_BYTES)) {
        return ASSIST_REJECTED_BAD_FIELD;
    }
    if (!manual_pub_key(request->due.post_id, request->due.revision, request->due.channel, expected)) {
        return ASSIST_REJECTED_BAD_FIELD;
    }
    if (!manual_all_zero(request->due.pub_id, ASSIST_ID_BYTES) &&
        memcmp(request->due.pub_id, expected, ASSIST_ID_BYTES) != 0) {
        return ASSIST_REJECTED_BAD_FIELD;
    }
    memcpy(pub_id, expected, ASSIST_ID_BYTES);
    return 0;
}

static bool pack_already_seen(const manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    return manual_find_open_by_pub(state, pub_id) != MANUAL_NO_SLOT ||
           manual_find_history_by_pub(state, pub_id) != MANUAL_NO_SLOT;
}

static void fill_opened_payload(const manual_open_req *request, const uint8_t pub_id[ASSIST_ID_BYTES],
                                assist_manual_opened *opened) {
    memset(opened, 0, sizeof *opened);
    memcpy(opened->pub_id, pub_id, ASSIST_ID_BYTES);
    memcpy(opened->post_id, request->due.post_id, ASSIST_ID_BYTES);
    opened->due_utc = request->due.due_utc;
    opened->revision = request->due.revision;
    opened->attempt = request->due.attempt;
    opened->channel = request->due.channel;
    memcpy(opened->approval_hash, request->approval_hash, ASSIST_HASH_BYTES);
}

static bool emit_open_events(const manual_open_req *request, const uint8_t pub_id[ASSIST_ID_BYTES],
                             manual_outcome *outcome) {
    assist_manual_opened opened;
    assist_manual_alerted alerted;
    editorial_pub_waits_person wait;
    fill_opened_payload(request, pub_id, &opened);
    memset(&alerted, 0, sizeof alerted);
    memcpy(alerted.pub_id, pub_id, ASSIST_ID_BYTES);
    alerted.due_utc = request->due.due_utc;
    alerted.revision = request->due.revision;
    alerted.channel = request->due.channel;
    memset(&wait, 0, sizeof wait);
    memcpy(wait.pub_id, pub_id, ASSIST_ID_BYTES);
    wait.channel = request->due.channel;
    wait.reason = EDITORIAL_WAIT_MANUAL;
    outcome->status = MANUAL_OUTCOME_ACCEPTED;
    return manual_emit_fixed(outcome, ASSIST_MANUAL_OPENED, &opened, sizeof opened) &&
           manual_emit_fixed(outcome, ASSIST_MANUAL_ALERTED, &alerted, sizeof alerted) &&
           manual_emit_fixed(outcome, EDITORIAL_PUB_WAITS_PERSON, &wait, sizeof wait);
}

bool manual_open(const manual_state *state, const manual_open_req *request, manual_outcome *outcome) {
    uint8_t pub_id[ASSIST_ID_BYTES] = {0};
    uint8_t reason;
    if (outcome == NULL) return false;
    manual_clear_outcome(outcome);
    if (state == NULL || request == NULL) return manual_emit_reject(outcome, pub_id, ASSIST_REJECTED_BAD_FIELD);
    reason = check_open_fields(request, pub_id);
    if (reason != 0) return manual_emit_reject(outcome, pub_id, reason);
    if (pack_already_seen(state, pub_id)) {
        outcome->status = MANUAL_OUTCOME_IGNORED;
        return true;
    }
    if (manual_safe_open_count(state) >= MANUAL_OPEN_CAP) {
        return manual_emit_reject(outcome, pub_id, ASSIST_REJECTED_FULL);
    }
    return emit_open_events(request, pub_id, outcome);
}

static void fill_link_view(const uint8_t pub_id[ASSIST_ID_BYTES], int64_t recorded_utc,
                           const manual_history_record *record, manual_link_view *answer) {
    uint16_t url_bytes;
    if (answer == NULL) return;
    memset(answer, 0, sizeof *answer);
    url_bytes = record->url_bytes > ASSIST_URL_MAX ? ASSIST_URL_MAX : record->url_bytes;
    memcpy(answer->pub_id, pub_id, ASSIST_ID_BYTES);
    answer->recorded_utc = recorded_utc;
    answer->person = record->person;
    answer->url_bytes = url_bytes;
    answer->channel = record->channel;
    if (url_bytes > 0) memcpy(answer->url, record->url, url_bytes);
}

static void fill_new_link_view(const manual_open_pack *pack, const manual_link_req *request,
                               manual_link_view *answer) {
    if (answer == NULL) return;
    memset(answer, 0, sizeof *answer);
    memcpy(answer->pub_id, pack->pub_id, ASSIST_ID_BYTES);
    answer->recorded_utc = request->now_utc;
    answer->person = request->person;
    answer->url_bytes = request->url_bytes;
    answer->channel = pack->channel;
    memcpy(answer->url, request->url, request->url_bytes);
}

static void fill_live_event(const manual_open_pack *pack, const manual_link_req *request,
                            editorial_pub_live *live) {
    memset(live, 0, sizeof *live);
    memcpy(live->pub_id, pack->pub_id, ASSIST_ID_BYTES);
    live->live_utc = request->now_utc;
    live->person = request->person;
    live->url_bytes = request->url_bytes;
    live->channel = pack->channel;
    live->actor = EDITORIAL_PUB_ACTOR_PERSON;
    live->confirmed = 0;
}

static bool emit_link_events(const manual_open_pack *pack, const manual_link_req *request,
                             manual_outcome *outcome) {
    assist_manual_link_recorded recorded;
    editorial_pub_live live;
    ev_bytes tail = {.bytes = (const unsigned char *)request->url, .len = request->url_bytes};
    ev_bytes rec_bytes;
    ev_bytes live_bytes;
    memset(&recorded, 0, sizeof recorded);
    memcpy(recorded.pub_id, pack->pub_id, ASSIST_ID_BYTES);
    recorded.recorded_utc = request->now_utc;
    recorded.person = request->person;
    recorded.url_bytes = request->url_bytes;
    recorded.channel = pack->channel;
    fill_live_event(pack, request, &live);
    rec_bytes = (ev_bytes){.bytes = (const unsigned char *)&recorded, .len = sizeof recorded};
    live_bytes = (ev_bytes){.bytes = (const unsigned char *)&live, .len = sizeof live};
    outcome->status = MANUAL_OUTCOME_ACCEPTED;
    return manual_emit_tailed(outcome, ASSIST_MANUAL_LINK_RECORDED, rec_bytes, tail) &&
           manual_emit_tailed(outcome, EDITORIAL_PUB_LIVE, live_bytes, tail);
}

static bool check_link_req(const manual_link_req *request) {
    if (manual_all_zero(request->pub_id, ASSIST_ID_BYTES) || request->person == 0) return false;
    return manual_url_valid(request->url, request->url_bytes);
}

bool manual_record_link(const manual_state *state, const manual_link_req *request, manual_link_view *answer,
                        manual_outcome *outcome) {
    uint32_t slot;
    if (answer != NULL) memset(answer, 0, sizeof *answer);
    if (outcome == NULL) return false;
    manual_clear_outcome(outcome);
    if (state == NULL || request == NULL) return manual_emit_reject(outcome, NULL, ASSIST_REJECTED_BAD_FIELD);
    if (!check_link_req(request)) return manual_emit_reject(outcome, request->pub_id, ASSIST_REJECTED_BAD_FIELD);
    slot = manual_find_history_by_pub(state, request->pub_id);
    if (slot != MANUAL_NO_SLOT && state->history[slot].state == MANUAL_PACK_LINKED) {
        outcome->status = MANUAL_OUTCOME_DUPLICATE;
        fill_link_view(request->pub_id, state->history[slot].closed_utc, &state->history[slot], answer);
        return true;
    }
    slot = manual_find_open_by_pub(state, request->pub_id);
    if (slot == MANUAL_NO_SLOT) return manual_emit_reject(outcome, request->pub_id, ASSIST_REJECTED_NOT_FOUND);
    fill_new_link_view(&state->open_packs[slot], request, answer);
    return emit_link_events(&state->open_packs[slot], request, outcome);
}

static bool check_close_req(const manual_close_req *request) {
    if (manual_all_zero(request->pub_id, ASSIST_ID_BYTES) || request->person == 0) return false;
    return request->close_reason >= ASSIST_MANUAL_CLOSE_CANCELLED &&
           request->close_reason <= ASSIST_MANUAL_CLOSE_OTHER;
}

static void fill_failed_event(const manual_open_pack *pack, const manual_close_req *request, uint16_t text_len,
                              editorial_pub_failed *failed) {
    memset(failed, 0, sizeof *failed);
    memcpy(failed->pub_id, pack->pub_id, ASSIST_ID_BYTES);
    failed->person = request->person;
    failed->error_bytes = text_len;
    failed->channel = pack->channel;
    failed->actor = EDITORIAL_PUB_ACTOR_PERSON;
    failed->retryable = 0;
}

static bool emit_close_events(const manual_open_pack *pack, const manual_close_req *request,
                              manual_outcome *outcome) {
    assist_manual_closed closed;
    editorial_pub_failed failed;
    const char *text = manual_close_reason_text(request->close_reason);
    uint16_t text_len = manual_u16_of_size(strlen(text));
    ev_bytes tail = {.bytes = (const unsigned char *)text, .len = text_len};
    ev_bytes fail_bytes;
    memset(&closed, 0, sizeof closed);
    memcpy(closed.pub_id, pack->pub_id, ASSIST_ID_BYTES);
    closed.closed_utc = request->now_utc;
    closed.person = request->person;
    closed.channel = pack->channel;
    closed.reason = request->close_reason;
    fill_failed_event(pack, request, text_len, &failed);
    fail_bytes = (ev_bytes){.bytes = (const unsigned char *)&failed, .len = sizeof failed};
    outcome->status = MANUAL_OUTCOME_ACCEPTED;
    return manual_emit_fixed(outcome, ASSIST_MANUAL_CLOSED, &closed, sizeof closed) &&
           manual_emit_tailed(outcome, EDITORIAL_PUB_FAILED, fail_bytes, tail);
}

bool manual_close_unposted(const manual_state *state, const manual_close_req *request, manual_outcome *outcome) {
    uint32_t slot;
    if (outcome == NULL) return false;
    manual_clear_outcome(outcome);
    if (state == NULL || request == NULL) return manual_emit_reject(outcome, NULL, ASSIST_REJECTED_BAD_FIELD);
    if (!check_close_req(request)) return manual_emit_reject(outcome, request->pub_id, ASSIST_REJECTED_BAD_FIELD);
    slot = manual_find_open_by_pub(state, request->pub_id);
    if (slot == MANUAL_NO_SLOT) return manual_emit_reject(outcome, request->pub_id, ASSIST_REJECTED_NOT_FOUND);
    return emit_close_events(&state->open_packs[slot], request, outcome);
}
