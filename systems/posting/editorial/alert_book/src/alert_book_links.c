#include <string.h>

#include "systems/posting/editorial/alert_book/alert_book_write.h"

static void link_store(posting_alerts_state *state, const posting_alert_link *value) {
    uint32_t slot;
    if (state == NULL || value == NULL || posting_alerts_zero(value->key, EDITORIAL_ID_BYTES)) return;
    slot = state->link_head % POSTING_ALERTS_LINKS;
    state->links[slot] = *value;
    state->links[slot].used = 1u;
    state->link_head = (slot + 1u) % POSTING_ALERTS_LINKS;
    if (state->link_count < POSTING_ALERTS_LINKS) state->link_count += 1u;
}

static void link_value(posting_alert_link *value, uint8_t link_kind, const uint8_t key[EDITORIAL_ID_BYTES]) {
    memset(value, 0, sizeof *value);
    memcpy(value->key, key, EDITORIAL_ID_BYTES);
    value->kind = link_kind;
    value->used = 1u;
}

void posting_alerts_link_pub(posting_alerts_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                             const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_alert_link value;
    const posting_plan *plan = state == NULL || post_id == NULL ? NULL : posting_plans_of(&state->plans, post_id);
    if (pub_id == NULL) return;
    link_value(&value, POSTING_ALERT_LINK_PUB, pub_id);
    memcpy(value.pub_id, pub_id, EDITORIAL_ID_BYTES);
    if (post_id != NULL) memcpy(value.post_id, post_id, EDITORIAL_ID_BYTES);
    if (plan != NULL) memcpy(value.sent_from, plan->written_from, sizeof value.sent_from);
    link_store(state, &value);
}

void posting_alerts_link_job(posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                             const uint8_t pub_id[EDITORIAL_ID_BYTES], const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_alert_link value;
    if (job_id == NULL) return;
    link_value(&value, POSTING_ALERT_LINK_JOB, job_id);
    if (pub_id != NULL) memcpy(value.pub_id, pub_id, EDITORIAL_ID_BYTES);
    if (post_id != NULL) memcpy(value.post_id, post_id, EDITORIAL_ID_BYTES);
    link_store(state, &value);
}

const posting_alert_link *posting_alerts_link_find(const posting_alerts_state *state, uint8_t link_kind,
                                                   const uint8_t key[EDITORIAL_ID_BYTES]) {
    if (state == NULL || key == NULL) return NULL;
    for (uint32_t slot = 0; slot < POSTING_ALERTS_LINKS; slot++) {
        const posting_alert_link *link = &state->links[slot];
        if (link->used == 0 || link->kind != link_kind) continue;
        if (memcmp(link->key, key, EDITORIAL_ID_BYTES) == 0) return link;
    }
    return NULL;
}

bool posting_alerts_linked_pub_is(const posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                                  const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_link *link = posting_alerts_link_find(state, POSTING_ALERT_LINK_JOB, job_id);
    return link != NULL && memcmp(link->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0;
}

bool posting_alerts_linked_post_is(const posting_alerts_state *state, const uint8_t job_id[EDITORIAL_ID_BYTES],
                                   const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_alert_link *link = posting_alerts_link_find(state, POSTING_ALERT_LINK_JOB, job_id);
    return link != NULL && memcmp(link->post_id, post_id, EDITORIAL_ID_BYTES) == 0;
}
