#include "systems/posting/editorial/posting_alerts/src/posting_alerts_internal.h"

static const uint16_t FOREIGN_KINDS[POSTING_ALERTS_SLOTS] = {
    CHANNELS_SWITCH_SET, CHANNELS_ALERT, CHANNELS_ENDED, CHANNELS_CONFIRMED, ASSIST_MANUAL_OPENED,
    ASSIST_MANUAL_ALERTED, ASSIST_MANUAL_LINK_RECORDED, ASSIST_MANUAL_CLOSED, ASSIST_JOB_OPENED,
    ASSIST_JOB_REPORTED, ASSIST_LEASE_EXPIRED, ASSIST_DESK_SITE_SET, CHANNELS_STORY_REFUSED,
    CHANNELS_NOTICE_ENDED, CHANNELS_KEY_CHANGED, CHANNELS_STORE_SEEN,
};

static uint16_t kind_of_fold(const ev_fold *fold) {
    uint32_t slot = (uint32_t)fold->kind - POSTING_ALERTS_SLOT_SWITCH_SET;
    return fold->kind >= POSTING_ALERTS_SLOT_SWITCH_SET && slot < POSTING_ALERTS_SLOTS ? FOREIGN_KINDS[slot] : fold->kind;
}

static const ev_fold *fold_for(uint16_t kind) {
    const ev_selector *selector = &posting_alerts_module.selectors[0];
    for (size_t index = 0; index < selector->fold_count; index++) {
        if (kind_of_fold(&selector->folds[index]) == kind) return &selector->folds[index];
    }
    return NULL;
}

bool posting_alerts_fold(posting_alerts_state *state, const ev_head *head, const void *payload) {
    const ev_fold *fold;
    if (state == NULL || head == NULL) return false;
    fold = fold_for(head->kind);
    if ((head->len > 0 && payload == NULL) || fold == NULL || head->len < fold->least) {
        posting_alerts_note_unapplied(state);
        return false;
    }
    fold->fold(state, head, payload);
    return true;
}
