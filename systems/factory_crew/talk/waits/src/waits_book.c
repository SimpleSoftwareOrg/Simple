#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/talk/waits/src/waits_glue.h"

const waits_run *waits_find_run(const waits_book *book, uint64_t run) {
    if (run == 0) return NULL;
    for (uint32_t index = 0; index < WAITS_RUNS; index++) {
        if (book->runs[index].run == run) return &book->runs[index];
    }
    return NULL;
}

waits_run *waits_run_mut(waits_book *book, uint64_t run) {
    const waits_run *found = waits_find_run(book, run);
    return found == NULL ? NULL : &book->runs[found - book->runs];
}

uint32_t waits_active_count(const waits_run *entry) {
    uint32_t count = 0;
    if (entry == NULL) return 0;
    for (uint32_t index = 0; index < WAITS_PER_RUN; index++) {
        if (entry->slots[index].state != WAITS_STATE_EMPTY) count++;
    }
    return count;
}

static bool is_older_idle(const waits_run *candidate, const waits_run *current) {
    if (current == NULL) return true;
    if (candidate->last_us != current->last_us) return candidate->last_us < current->last_us;
    return candidate->run < current->run;
}

waits_run *waits_ensure_run(waits_book *book, uint64_t run) {
    waits_run *found = waits_run_mut(book, run);
    waits_run *oldest = NULL;
    if (found != NULL) return found;
    for (uint32_t index = 0; index < WAITS_RUNS; index++) {
        waits_run *entry = &book->runs[index];
        if (entry->run == 0) return entry;
        if (waits_active_count(entry) == 0 && is_older_idle(entry, oldest)) oldest = entry;
    }
    return oldest;
}

waits_slot *waits_find_key(waits_run *entry, uint64_t key) {
    if (entry == NULL) return NULL;
    for (uint32_t index = 0; index < WAITS_PER_RUN; index++) {
        if (entry->slots[index].state != WAITS_STATE_EMPTY && entry->slots[index].key == key) {
            return &entry->slots[index];
        }
    }
    return NULL;
}

const waits_slot *waits_find_slot(const waits_book *book, uint64_t run, uint64_t key) {
    const waits_run *entry = waits_find_run(book, run);
    if (entry == NULL) return NULL;
    for (uint32_t index = 0; index < WAITS_PER_RUN; index++) {
        if (entry->slots[index].state != WAITS_STATE_EMPTY && entry->slots[index].key == key) {
            return &entry->slots[index];
        }
    }
    return NULL;
}

bool waits_key_done(const waits_run *entry, uint64_t key) {
    if (entry == NULL) return false;
    for (uint32_t index = 0; index < WAITS_DONE_PER_RUN; index++) {
        if (entry->done[index].used != 0 && entry->done[index].key == key) return true;
    }
    return false;
}

static bool was_refused(const waits_book *book, uint64_t run, uint64_t key) {
    for (uint32_t index = 0; index < WAITS_REFUSED; index++) {
        if (book->refused[index].run == run && book->refused[index].key == key) return true;
    }
    return false;
}

bool waits_asked_before(const waits_book *book, uint64_t run, uint64_t key) {
    if (waits_find_slot(book, run, key) != NULL) return true;
    if (waits_key_done(waits_find_run(book, run), key)) return true;
    return was_refused(book, run, key);
}

uint32_t waits_place_of(const waits_book *book, uint64_t seq) {
    uint32_t place = 0;
    if (seq == 0) return WAITS_HAPPENED;
    while (place < WAITS_HAPPENED && book->happened[place].seq != seq) place++;
    return place;
}

static bool is_for_run(const waits_run *entry, const waits_happened *row) {
    if (row->is_given != 0 && row->target_run != entry->run) return false;
    if (row->is_given == 0 && row->from_run == entry->run) return false;
    return true;
}

static bool is_about(const waits_slot *slot, const waits_happened *row) {
    if (slot->about == 0 || row->about == slot->about) return true;
    return slot->what == CREW_WAIT_FOR_MESSAGE && row->seq == slot->about;
}

static bool is_fresh(const waits_run *entry, const waits_slot *slot, const waits_happened *row, uint32_t place) {
    if (slot->what == CREW_WAIT_FOR_ANSWER && slot->about != 0) return true;
    if (row->seq > slot->asked_seq) return true;
    return (entry->seen & (UINT64_C(1) << place)) == 0;
}

bool waits_matches_place(const waits_book *book, const waits_run *entry, const waits_slot *slot, uint32_t place) {
    const waits_happened *row = &book->happened[place];
    if (row->seq == 0 || row->what != slot->what) return false;
    return is_for_run(entry, row) && is_about(slot, row) && is_fresh(entry, slot, row, place);
}

const waits_happened *waits_find_match(const waits_book *book, const waits_run *entry, const waits_slot *slot) {
    uint32_t start = book->happened_next % WAITS_HAPPENED;
    for (uint32_t step = 0; step < WAITS_HAPPENED; step++) {
        uint32_t place = (start + step) % WAITS_HAPPENED;
        if (waits_matches_place(book, entry, slot, place)) return &book->happened[place];
    }
    return NULL;
}

static bool scan_run_match(const waits_book *book, const waits_run *entry, waits_match *found) {
    for (uint32_t index = 0; index < WAITS_PER_RUN; index++) {
        const waits_slot *slot = &entry->slots[index];
        const waits_happened *row = NULL;
        if (slot->state != WAITS_STATE_OPEN) continue;
        row = waits_find_match(book, entry, slot);
        if (row != NULL) {
            *found = (waits_match){.entry = entry, .slot = slot, .result = row->seq};
            return true;
        }
    }
    return false;
}

bool waits_find_open_match(const waits_book *book, waits_match *found) {
    for (uint32_t index = 0; index < WAITS_RUNS; index++) {
        const waits_run *entry = &book->runs[index];
        if (entry->run != 0 && scan_run_match(book, entry, found)) return true;
    }
    return false;
}

bool waits_has_ready_match(const waits_book *book) {
    waits_match found;
    return waits_find_open_match(book, &found);
}

static bool is_earlier_due(const waits_slot *slot, int64_t now_us, const waits_match *best) {
    if (slot->state != WAITS_STATE_OPEN || slot->has_time == 0 || slot->until_us > now_us) return false;
    if (waits_ask_rule(slot, now_us).verdict == WAITRULE_HOLD) return false;
    if (best->slot == NULL || slot->until_us < best->slot->until_us) return true;
    return slot->until_us == best->slot->until_us && slot->asked_us < best->slot->asked_us;
}

bool waits_find_earliest_due(const waits_book *book, int64_t now_us, waits_match *found) {
    *found = (waits_match){0};
    for (uint32_t index = 0; index < WAITS_RUNS * WAITS_PER_RUN; index++) {
        const waits_run *entry = &book->runs[index / WAITS_PER_RUN];
        const waits_slot *slot = &entry->slots[index % WAITS_PER_RUN];
        if (entry->run != 0 && is_earlier_due(slot, now_us, found)) {
            found->entry = entry;
            found->slot = slot;
        }
    }
    return found->slot != NULL;
}

int64_t waits_add_seconds(int64_t base_us, uint32_t seconds) {
    int64_t delta_us = (int64_t)seconds * WAITS_SECOND_US;
    if (base_us > INT64_MAX - delta_us) return INT64_MAX;
    return base_us + delta_us;
}

static uint32_t clamp_seconds(uint64_t span_s) {
    uint32_t result = 0;
    uint64_t left = span_s > UINT32_MAX ? UINT32_MAX : span_s;
    for (uint32_t bit = 2147483648u; bit > 0; bit /= 2u) {
        if (left < bit) continue;
        left -= bit;
        result += bit;
    }
    return result;
}

uint32_t waits_elapsed_seconds(int64_t start_us, int64_t now_us) {
    uint64_t span_us;
    if (start_us == INT64_MIN || now_us <= start_us) return 0;
    span_us = (uint64_t)now_us - (uint64_t)start_us;
    return clamp_seconds(span_us / (uint64_t)WAITS_SECOND_US);
}

static bool can_be_woken(const waits_slot *slot) {
    return slot->what == CREW_WAIT_FOR_MESSAGE || slot->what == CREW_WAIT_FOR_ANSWER;
}

waitrule_answer waits_ask_rule(const waits_slot *slot, int64_t now_us) {
    waitrule_rule rule = waitrule_usual();
    waitrule_wait query = {.warm_s = slot->warm_s,
                           .held_s = slot->has_time != 0 ? waits_elapsed_seconds(slot->asked_us, now_us) : 0,
                           .waited_s = slot->has_time != 0 ? waits_elapsed_seconds(slot->started_us, now_us) : 0,
                           .expected_s = 0,
                           .stills = slot->stills,
                           .can_go_on = can_be_woken(slot)};
    return waitrule_ask(&rule, &query);
}

uint32_t waits_resume_count(const waits_book *book) {
    return book->resume_count;
}

const waits_resume *waits_resume_at(const waits_book *book, uint32_t index) {
    if (index >= book->resume_count) return NULL;
    return &book->resumes[(book->resume_head + index) % WAITS_RESUMES];
}

static bool find_earliest_open(const waits_book *book, bool *has_time, bool *has_untimed, int64_t *earliest_us) {
    bool any = false;
    *has_time = false;
    *has_untimed = false;
    *earliest_us = INT64_MAX;
    for (uint32_t index = 0; index < WAITS_RUNS * WAITS_PER_RUN; index++) {
        const waits_run *entry = &book->runs[index / WAITS_PER_RUN];
        const waits_slot *slot = &entry->slots[index % WAITS_PER_RUN];
        if (entry->run == 0 || slot->state != WAITS_STATE_OPEN) continue;
        any = true;
        if (slot->has_time == 0) *has_untimed = true;
        if (slot->has_time != 0 && (!*has_time || slot->until_us < *earliest_us)) {
            *has_time = true;
            *earliest_us = slot->until_us;
        }
    }
    return any;
}

static int64_t ceil_seconds_left(int64_t now_us, int64_t earliest_us) {
    uint64_t left_us;
    uint64_t max_us = (uint64_t)CLOCKWAKE_DATA_MAX_S * (uint64_t)WAITS_SECOND_US;
    if (earliest_us <= now_us) return 0;
    left_us = (uint64_t)earliest_us - (uint64_t)now_us;
    if (left_us >= max_us) return CLOCKWAKE_DATA_MAX_S;
    return (int64_t)((left_us + (uint64_t)WAITS_SECOND_US - 1u) / (uint64_t)WAITS_SECOND_US);
}

clockwake_need waits_need(const waits_book *book, int64_t now_us) {
    bool has_time = false;
    bool has_untimed = false;
    int64_t earliest_us = INT64_MAX;
    clockwake_need need;
    if (!find_earliest_open(book, &has_time, &has_untimed, &earliest_us)) return (clockwake_need){0};
    if (now_us == INT64_MIN || !has_time) return clockwake_data(0, false);
    if (waits_has_ready_match(book)) return clockwake_data(0, true);
    need = clockwake_data(ceil_seconds_left(now_us, earliest_us), true);
    return has_untimed ? clockwake_least(need, clockwake_data(0, false)) : need;
}
