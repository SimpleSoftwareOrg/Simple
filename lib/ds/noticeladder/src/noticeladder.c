#include "lib/ds/noticeladder/noticeladder.h"

#include <stdbool.h>
#include <stdint.h>

static uint32_t length_of(const noticeladder_row *row) {
    uint32_t length = 0;
    while (length < NOTICELADDER_STAGES && row->steps[length] != NOTICELADDER_NOBODY) length++;
    return length;
}

static uint32_t place_of(const noticeladder_row *row, noticeladder_step step) {
    uint32_t length = length_of(row);
    uint32_t place = 0;
    while (place < length && row->steps[place] != step) place++;
    return place;
}

static bool stage_ok(const noticeladder_row *row, uint32_t place) {
    uint32_t length = length_of(row);
    if (place >= length) return row->steps[place] == NOTICELADDER_NOBODY;
    if (row->steps[place] > NOTICELADDER_PERSON) return false;
    if (place_of(row, row->steps[place]) != place) return false;
    return place + 1 == length || row->minutes[place] != 0;
}

bool noticeladder_row_ok(const noticeladder_row *row) {
    uint32_t length = length_of(row);
    for (uint32_t place = 0; place < NOTICELADDER_STAGES; place++) {
        if (!stage_ok(row, place)) return false;
    }
    return length != 0 && row->steps[length - 1] >= NOTICELADDER_OWNERS;
}

static uint32_t whom(noticeladder_step step) {
    return 1u << (step - 1u);
}

static bool reached(const noticeladder_entry *entry, noticeladder_step step) {
    return (entry->reachable & whom(step)) != 0;
}

static bool kept_at_lead(const noticeladder_entry *entry) {
    return entry->held && reached(entry, NOTICELADDER_LEAD);
}

static bool passed_over(const noticeladder_entry *entry, noticeladder_step step) {
    return !reached(entry, step) || (kept_at_lead(entry) && step >= NOTICELADDER_OWNERS);
}

static uint64_t wait_of(const noticeladder_row *row, uint32_t place) {
    return (uint64_t)row->minutes[place] * NOTICELADDER_MINUTE_S;
}

static uint64_t later(uint64_t from_s, uint64_t wait_s) {
    return from_s > UINT64_MAX - wait_s ? UINT64_MAX : from_s + wait_s;
}

static uint32_t last_of(const noticeladder_row *row, const noticeladder_entry *entry) {
    uint32_t length = length_of(row);
    uint32_t lead = place_of(row, NOTICELADDER_LEAD);
    return kept_at_lead(entry) && lead < length ? lead : length - 1;
}

static bool is_end(const noticeladder_row *row, const noticeladder_entry *entry) {
    uint32_t place = place_of(row, entry->step);
    if (kept_at_lead(entry) && entry->step == NOTICELADDER_LEAD) return true;
    return place < length_of(row) && place >= last_of(row, entry);
}

static bool waits(const noticeladder_row *row, const noticeladder_entry *entry, uint64_t now_s) {
    uint32_t place = place_of(row, entry->step);
    uint64_t passed = now_s > entry->since_s ? now_s - entry->since_s : 0;
    if (place >= length_of(row) || entry->users_hurt) return false;
    return reached(entry, entry->step) && passed < wait_of(row, place);
}

static uint32_t first_of(const noticeladder_row *row, const noticeladder_entry *entry) {
    uint32_t place = place_of(row, entry->step);
    uint32_t agent = place_of(row, NOTICELADDER_AGENT);
    if (place < length_of(row)) return place + 1;
    return entry->step == NOTICELADDER_LEAD && agent < length_of(row) ? agent + 1 : 0;
}

static noticeladder_answer go_on(const noticeladder_row *row, const noticeladder_entry *entry, uint64_t now_s) {
    uint32_t last = last_of(row, entry);
    noticeladder_answer answer = {.move = NOTICELADDER_GO, .step = kept_at_lead(entry) ? NOTICELADDER_LEAD : row->steps[last]};
    for (uint32_t place = first_of(row, entry); place < last; place++) {
        if (passed_over(entry, row->steps[place])) continue;
        answer.tell |= whom(row->steps[place]);
        if (entry->users_hurt) continue;
        answer.step = row->steps[place];
        answer.until_s = later(now_s, wait_of(row, place));
        return answer;
    }
    answer.tell |= whom(answer.step);
    return answer;
}

noticeladder_answer noticeladder_next(const noticeladder_row *row, const noticeladder_entry *entry, uint64_t now_s) {
    if (!noticeladder_row_ok(row)) return (noticeladder_answer){.move = NOTICELADDER_REFUSED};
    if (is_end(row, entry)) return (noticeladder_answer){.move = NOTICELADDER_END, .step = entry->step};
    if (!waits(row, entry, now_s)) return go_on(row, entry, now_s);
    uint64_t until_s = later(entry->since_s, wait_of(row, place_of(row, entry->step)));
    return (noticeladder_answer){.until_s = until_s, .move = NOTICELADDER_STAY, .step = entry->step};
}
