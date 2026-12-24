#include "lib/ds/noticerule/noticerule.h"

#include <stdbool.h>
#include <stdint.h>

enum { FACTS_KNOWN = NOTICERULE_FACT_NO_UNDO | NOTICERULE_FACT_USERS_HURT | NOTICERULE_FACT_STANDSTILL };

static bool undoable(const noticerule_entry *entry) {
    return entry->can_undo && (entry->facts & NOTICERULE_FACT_NO_UNDO) == 0;
}

noticerule_loudness noticerule_level(const noticerule_row *row, uint32_t facts, uint32_t choices) {
    bool needs_action = row->action != NOTICERULE_ACTION_NONE || choices != 0;
    if ((facts & row->may_claim & FACTS_KNOWN) != 0) return NOTICERULE_NOW;
    return needs_action ? NOTICERULE_FOR_YOU : NOTICERULE_NEWS;
}

noticerule_end noticerule_silence(const noticerule_entry *entry, uint64_t now) {
    bool proposes = entry->proposal != 0;
    bool allowed = entry->proposal <= entry->choices && undoable(entry) && entry->until != 0;
    if (proposes && !allowed) return NOTICERULE_REFUSED;
    if (entry->until == 0) return NOTICERULE_STAY;
    if (now < entry->until) return NOTICERULE_WAIT;
    return proposes ? NOTICERULE_TAKE : NOTICERULE_STAY;
}

bool noticerule_counts(const noticerule_row *row, const noticerule_entry *entry, noticerule_step step, noticerule_way way) {
    bool known = step >= NOTICERULE_STEP_AGENT && step <= NOTICERULE_STEP_PERSON;
    bool own_is_enough = row->answer == NOTICERULE_WAY_OWN;
    if (way == NOTICERULE_WAY_OWN) return known && own_is_enough;
    if (way == NOTICERULE_WAY_TOUCH) return known && (own_is_enough || row->answer == NOTICERULE_WAY_TOUCH);
    return way == NOTICERULE_WAY_LEAD && step == NOTICERULE_STEP_LEAD && own_is_enough && undoable(entry);
}
