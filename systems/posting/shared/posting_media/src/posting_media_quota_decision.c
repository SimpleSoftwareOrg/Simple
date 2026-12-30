#include <string.h>

#include "systems/posting/shared/posting_media/posting_media.h"

static void quota_rate_limit(uint32_t retry_after_s, posting_media_quota_decision *dest) {
    uint32_t wait_s = retry_after_s < POSTING_MEDIA_LIMITED_WAIT_MIN_S ? POSTING_MEDIA_LIMITED_WAIT_MIN_S : retry_after_s;
    dest->action = POSTING_MEDIA_QUOTA_RATE_LIMIT;
    dest->wait_s = posting_media_clamp_wait(wait_s);
}

void posting_media_quota_decide(uint8_t outcome, uint32_t retry_after_s, posting_media_quota_decision *dest) {
    memset(dest, 0, sizeof *dest);
    if (outcome == POSTING_MEDIA_OUTCOME_OK) {
        dest->action = POSTING_MEDIA_QUOTA_OK;
        return;
    }
    if (outcome == POSTING_MEDIA_OUTCOME_LIMITED) {
        quota_rate_limit(retry_after_s, dest);
        return;
    }
    if (outcome == POSTING_MEDIA_OUTCOME_UNAUTHORIZED || outcome == POSTING_MEDIA_OUTCOME_NOT_CONFIGURED) {
        dest->action = POSTING_MEDIA_QUOTA_AUTH;
        dest->alert = 1;
        return;
    }
    dest->action = POSTING_MEDIA_QUOTA_RETRY;
    dest->wait_s = retry_after_s > POSTING_MEDIA_RETRY_WAIT_S ? retry_after_s : POSTING_MEDIA_RETRY_WAIT_S;
    dest->wait_s = posting_media_clamp_wait(dest->wait_s);
    dest->retryable = 1;
}
