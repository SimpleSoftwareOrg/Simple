#include "systems/posting/editorial/posting_plans/posting_plans.h"

#include <string.h>

#include "systems/posting/shared/posting_phase/posting_phase.h"

static uint32_t plan_slot(const posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < plans->count && slot < POSTING_PLANS_CAP; slot++) {
        if (memcmp(plans->rows[slot].post_id, post_id, EDITORIAL_ID_BYTES) == 0) return slot;
    }
    return POSTING_PLANS_CAP;
}

static posting_plan *plan_of(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = plan_slot(plans, post_id);
    return slot < POSTING_PLANS_CAP ? &plans->rows[slot] : NULL;
}

static posting_plan *plan_for(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_plan *plan = plan_of(plans, post_id);
    if (plan != NULL) return plan;
    if (plans->count >= POSTING_PLANS_CAP) {
        if (plans->refused < UINT32_MAX) plans->refused += 1u;
        return NULL;
    }
    plan = &plans->rows[plans->count];
    plans->count += 1u;
    memset(plan, 0, sizeof *plan);
    memcpy(plan->post_id, post_id, EDITORIAL_ID_BYTES);
    return plan;
}

void posting_plans_drafted(posting_plans *plans, const editorial_post_drafted *event) {
    posting_plan *plan = plan_for(plans, event->post_id);
    if (plan == NULL) return;
    plan->start_utc = posting_phase_start_of(event->event_id, event->event_start_utc);
    memcpy(plan->written_from, event->source_hash, sizeof plan->written_from);
    plan->channel = event->channel;
}

void posting_plans_scheduled(posting_plans *plans, const editorial_post_scheduled *event) {
    posting_plan *plan = plan_for(plans, event->post_id);
    if (plan == NULL) return;
    plan->due_utc = event->due_utc;
    plan->channel = event->channel;
    plan->state = POSTING_PLANS_PLANNED;
    memset(plan->pub_id, 0, sizeof plan->pub_id);
}

void posting_plans_went_out(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES],
                            const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    posting_plan *plan = plan_of(plans, post_id);
    if (plan == NULL || plan->state != POSTING_PLANS_PLANNED) return;
    memcpy(plan->pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(plan->online_from, plan->written_from, sizeof plan->online_from);
}

const posting_plan *posting_plans_out(const posting_plans *plans, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < plans->count && slot < POSTING_PLANS_CAP; slot++) {
        const posting_plan *plan = &plans->rows[slot];
        if (plan->state == POSTING_PLANS_PLANNED && memcmp(plan->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) return plan;
    }
    return NULL;
}

const posting_plan *posting_plans_of(const posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = plan_slot(plans, post_id);
    return slot < POSTING_PLANS_CAP ? &plans->rows[slot] : NULL;
}

const posting_plan *posting_plans_is_live(posting_plans *plans, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < plans->count && slot < POSTING_PLANS_CAP; slot++) {
        posting_plan *plan = &plans->rows[slot];
        if (plan->state != POSTING_PLANS_PLANNED && plan->state != POSTING_PLANS_LOST) continue;
        if (memcmp(plan->pub_id, pub_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (plan->state == POSTING_PLANS_PLANNED) plan->approved_start_utc = plan->start_utc;
        plan->state = POSTING_PLANS_ONLINE;
        return plan;
    }
    return NULL;
}

void posting_plans_let_go(posting_plans *plans, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < plans->count && slot < POSTING_PLANS_CAP; slot++) {
        posting_plan *plan = &plans->rows[slot];
        if (memcmp(plan->pub_id, pub_id, EDITORIAL_ID_BYTES) == 0) memset(plan->pub_id, 0, sizeof plan->pub_id);
    }
}

const posting_plan *posting_plans_gone(posting_plans *plans, const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    for (uint32_t slot = 0; slot < plans->count && slot < POSTING_PLANS_CAP; slot++) {
        posting_plan *plan = &plans->rows[slot];
        if (plan->state != POSTING_PLANS_ONLINE || memcmp(plan->pub_id, pub_id, EDITORIAL_ID_BYTES) != 0) continue;
        plan->state = POSTING_PLANS_LOST;
        return plan;
    }
    return NULL;
}

void posting_plans_note_online(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_plan *plan = plan_of(plans, post_id);
    if (plan != NULL) memcpy(plan->online_from, plan->written_from, sizeof plan->online_from);
}

void posting_plans_note_sent(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES], const uint8_t sent_from[POSTING_PLANS_MARK_BYTES]) {
    posting_plan *plan = plan_of(plans, post_id);
    if (plan != NULL) memcpy(plan->online_from, sent_from, sizeof plan->online_from);
}

bool posting_plans_online_from(const posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES], const uint8_t source_hash[EDITORIAL_HASH_BYTES]) {
    const posting_plan *plan = posting_plans_of(plans, post_id);
    return plan != NULL && memcmp(plan->online_from, source_hash, sizeof plan->online_from) == 0;
}

void posting_plans_ended(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_plan *plan = plan_of(plans, post_id);
    if (plan != NULL) plan->state = POSTING_PLANS_NONE;
}

const posting_plan *posting_plans_lose(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_plan *plan = plan_of(plans, post_id);
    if (plan == NULL || plan->state != POSTING_PLANS_PLANNED) return NULL;
    plan->state = POSTING_PLANS_LOST;
    plan->approved_start_utc = plan->start_utc;
    return plan;
}

const posting_plan *posting_plans_stop(posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_plan *plan = plan_of(plans, post_id);
    if (plan == NULL || plan->state != POSTING_PLANS_NONE) return posting_plans_lose(plans, post_id);
    plan->due_utc = 0;
    plan->state = POSTING_PLANS_LOST;
    plan->approved_start_utc = plan->start_utc;
    return plan;
}

const posting_plan *posting_plans_lost(const posting_plans *plans, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = plan_slot(plans, post_id);
    if (slot >= POSTING_PLANS_CAP || plans->rows[slot].state != POSTING_PLANS_LOST) return NULL;
    return &plans->rows[slot];
}
