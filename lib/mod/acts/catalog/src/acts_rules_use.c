#include <string.h>

#include "lib/base/core/units.h"
#include "lib/mod/acts/catalog/acts_rules.h"

static const int64_t use_us = (int64_t)ACTS_USE_MINUTES * CORE_SECONDS_PER_MINUTE * CORE_MICROS_PER_SECOND;

static bool same_act(const acts_asked *asked, const acts_accepted *accepted) {
    return accepted->kind == asked->kind && accepted->whose == asked->whose &&
           memcmp(accepted->subject_digest, asked->subject_digest, sizeof asked->subject_digest) == 0;
}

acts_use acts_may_use(const acts_asked *asked, const acts_accepted *accepted, const acts_own_clock *clock) {
    if (accepted->reference != asked->reference || accepted->asking_part != asked->asking_part) return ACTS_USE_NOT_MINE;
    if (!same_act(asked, accepted)) return ACTS_USE_OTHER_ACT;
    if (clock->tick_seq <= clock->accepted_seq) return ACTS_USE_OLD_CLOCK;
    if (clock->tick_time_us < 0) return ACTS_USE_NO_TIME;
    if (clock->tick_time_us >= accepted->until_us) return ACTS_USE_TOO_LATE;
    return clock->tick_time_us < accepted->until_us - use_us ? ACTS_USE_TOO_EARLY : ACTS_USE_NOW;
}
