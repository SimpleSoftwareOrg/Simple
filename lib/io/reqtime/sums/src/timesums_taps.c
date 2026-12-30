#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/io/reqtime/sums/src/timesums_internal.h"

enum { MS_US = 1000 };

static timesums_answers *answers_for(timesums *sums, int64_t day) {
    timesums_answers *held = &sums->answers[(uint64_t)day % TIMESUMS_ANSWER_DAYS];
    if (held->day > day) return NULL;
    if (held->day == day) return held;
    memset(held, 0, sizeof *held);
    held->day = day;
    return held;
}

void timesums_answered(timesums *sums, int64_t day, const timerow *row) {
    timesums_answers *held;
    if (row->kind != TIMEROW_PAGE && row->kind != TIMEROW_PRESS) return;
    held = answers_for(sums, day);
    if (held == NULL) return;
    held->numbers[held->next] = row->began_us;
    held->server_us[held->next] = row->whole_us > row->reader_us ? row->whole_us - row->reader_us : 0;
    held->next = (held->next + 1u) % TIMESUMS_ANSWERS;
}

static bool add_answer(const timesums_answers *held, int64_t number, uint64_t *server_us) {
    if (number == 0) return false;
    for (uint32_t back = 1; back <= TIMESUMS_ANSWERS; back++) {
        uint32_t place = (held->next + TIMESUMS_ANSWERS - back) % TIMESUMS_ANSWERS;
        if (held->numbers[place] == 0) return false;
        if (held->numbers[place] != number) continue;
        *server_us += held->server_us[place];
        return true;
    }
    return false;
}

static bool was_asked(const timetap *tap, uint32_t index) {
    return tap->numbers[index] != 0 || tap->sent_ms[index] != 0 || tap->answered_ms[index] != 0;
}

static bool server_part(const timesums_answers *held, const timetap *tap, uint64_t *server_us) {
    uint64_t asked_ms = 0;
    for (uint32_t index = 0; index < TIMETAP_REQUESTS; index++) {
        if (!was_asked(tap, index)) continue;
        if (tap->answered_ms[index] == 0 || tap->answered_ms[index] < tap->sent_ms[index]) return false;
        if (!add_answer(held, tap->numbers[index], server_us)) return false;
        asked_ms += tap->answered_ms[index] - tap->sent_ms[index];
    }
    return *server_us <= asked_ms * MS_US && asked_ms <= tap->drawn_ms;
}

static void add_drawn(timesums_taps *taps, const timesums_answers *held, const timetap *tap) {
    const uint64_t waited_us = (uint64_t)tap->drawn_ms * MS_US;
    const uint32_t length_us = core_at_most_u32(waited_us, UINT32_MAX);
    uint64_t server_us = 0;
    if (length_us == 0) {
        taps->unknown++;
        return;
    }
    if (length_us > taps->worst_us) taps->worst_us = length_us;
    taps->classes[timesums_class(length_us)]++;
    if (held == NULL || !server_part(held, tap, &server_us)) {
        taps->unknown++;
        return;
    }
    taps->known_us += waited_us;
    taps->server_us += server_us;
}

void timesums_tapped(timesums *sums, timesums_day *day, const timetap *tap) {
    timesums_taps *taps = &day->taps;
    taps->count++;
    if ((uint64_t)tap->drawn_ms * MS_US > TIMESUMS_SLOW_US) taps->slow++;
    if (tap->ended == TIMETAP_FAILED) taps->failed++;
    if (tap->ended == TIMETAP_LEFT || tap->ended == TIMETAP_HIDDEN) taps->left++;
    if (tap->ended == TIMETAP_DRAWN) add_drawn(taps, answers_for(sums, day->day), tap);
}
