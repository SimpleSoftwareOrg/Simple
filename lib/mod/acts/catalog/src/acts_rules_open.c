#include <stddef.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "lib/mod/acts/catalog/acts_rules.h"

static const int64_t wait_us = (int64_t)ACTS_WAIT_DAYS * CORE_SECONDS_PER_DAY * CORE_MICROS_PER_SECOND;
static const int64_t use_us = (int64_t)ACTS_USE_MINUTES * CORE_SECONDS_PER_MINUTE * CORE_MICROS_PER_SECOND;

uint32_t acts_held(const acts_waiting *waiting) {
    return waiting->count < ACTS_OPEN_MOST ? waiting->count : ACTS_OPEN_MOST;
}

const acts_open *acts_of(const acts_waiting *waiting, uint64_t act) {
    uint32_t count = acts_held(waiting);
    for (uint32_t index = 0; index < count; index++) {
        if (waiting->rows[index].act == act) return &waiting->rows[index];
    }
    return NULL;
}

const acts_open *acts_listed(const acts_waiting *waiting, uint32_t index) {
    uint32_t count = acts_held(waiting);
    uint32_t seen = 0;
    for (uint32_t place = 0; place < count; place++) {
        if (waiting->rows[place].asking_part == ACTS_PART_QUESTIONS) continue;
        if (seen == index) return &waiting->rows[place];
        seen++;
    }
    return NULL;
}

static int64_t later(int64_t from_us, int64_t wait) {
    return from_us > INT64_MAX - wait ? INT64_MAX : from_us + wait;
}

int64_t acts_end_asked(const acts_asked *event, int64_t asked_us) {
    int64_t wanted_us = event->kind == ACTS_INTO_TEAM ? INT64_MAX : event->until_us;
    int64_t latest = later(asked_us, wait_us);
    return wanted_us < latest ? wanted_us : latest;
}

int64_t acts_end_agreed(int64_t agreed_us) {
    return later(agreed_us, use_us);
}

bool acts_over(const acts_open *act, int64_t now_us) {
    return now_us != INT64_MIN && now_us >= act->until_us;
}

static bool same_question(const acts_open *row, const acts_asked *event) {
    return row->kind == event->kind && row->asking_part == event->asking_part && row->reference == event->reference &&
           memcmp(row->subject_digest, event->subject_digest, sizeof row->subject_digest) == 0;
}

acts_asking acts_may_ask(const acts_waiting *waiting, const acts_asked *event, int64_t now_us) {
    uint32_t count = acts_held(waiting);
    uint32_t open = 0;
    uint32_t from_asker = 0;
    for (uint32_t index = 0; index < count; index++) {
        const acts_open *row = &waiting->rows[index];
        if (acts_over(row, now_us)) continue;
        open++;
        if (same_question(row, event)) return ACTS_IS_KNOWN;
        if (row->asker == event->asker && row->asker_class == event->asker_class) from_asker++;
    }
    if (now_us == INT64_MIN) return ACTS_CAME_WITHOUT_TIME;
    if (acts_end_asked(event, now_us) <= now_us) return ACTS_CAME_TOO_LATE;
    if (from_asker >= ACTS_FROM_ONE_ASKER_MOST) return ACTS_ASKER_FULL;
    return open < ACTS_OPEN_MOST ? ACTS_IS_NEW : ACTS_ALL_FULL;
}
