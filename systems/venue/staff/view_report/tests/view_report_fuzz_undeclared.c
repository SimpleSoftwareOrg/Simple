#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/staff/view_report/tests/view_report_fuzz.h"

enum { TAIL_CAP = 96, SHOWN_LAST_DAY = 84005, DAY_SECONDS = 86400 };

typedef struct undeclared_total {
    uint64_t shifts;
    int32_t worked;
    int32_t first_night;
} undeclared_total;

typedef struct undeclared_reading {
    int32_t from_day;
    int32_t to_day;
    uint32_t person;
    uint32_t next;
    bool started;
    bool ended;
} undeclared_reading;

static shifts_person_shift seen[SHIFTS_EVENTS_CAP];

static int64_t clamp_utc(int64_t utc) {
    static const int64_t last_second = (int64_t)(SHOWN_LAST_DAY + 1) * DAY_SECONDS - 1;
    if (utc < 0) return 0;
    return utc > last_second ? last_second : utc;
}

static uint32_t next_person(uint32_t after) {
    const shifts_roster *roster = vr_roster();
    uint32_t best = 0;
    for (uint32_t entry = 0; entry < SHIFTS_EVENTS_CAP; entry++) {
        const shifts_entry *held = &roster->event[entry];
        if (held->state == SHIFTS_ENTRY_FREE) continue;
        for (uint32_t row = 0; row < held->n_rows && row < SHIFTS_PER_EVENT; row++) {
            uint32_t person = held->row[row].person;
            if (person > after && (best == 0 || person < best)) best = person;
        }
    }
    return best;
}

static void take(const shifts_person_shift *shift, const undeclared_reading *reading, undeclared_total *total) {
    int32_t night = eutime_night(clamp_utc(shift->event.start_utc), VENUE_CALENDAR_UTC_OFFSET_S);
    const staff_contract *contract = contracts_of(vr_book(), shift->shift.person, night);
    contracts_minutes minutes;
    if (night < reading->from_day || night > reading->to_day) return;
    if (contracts_declared(vr_book(), shift->shift.person, night)) return;
    if (total->shifts == 0u || night < total->first_night) total->first_night = night;
    total->shifts++;
    if (!contracts_shift_minutes(shift->shift.start_utc, shift->shift.end_utc, contract == NULL ? 0u : contract->break_minutes, &minutes)) return;
    total->worked = minutes.worked > INT32_MAX - total->worked ? INT32_MAX : total->worked + minutes.worked;
}

static undeclared_total total_of(const undeclared_reading *reading, uint32_t person) {
    contracts_world world = vr_world();
    shifts_query query = {.person = person,
                          .from_utc = eutime_night_start_utc(reading->from_day - 1, VENUE_CALENDAR_UTC_OFFSET_S),
                          .to_utc = eutime_night_start_utc(reading->to_day + 2, VENUE_CALENDAR_UTC_OFFSET_S)};
    undeclared_total total = {0, 0, 0};
    size_t count = shifts_of_person(world.reader, &query, seen, SHIFTS_EVENTS_CAP);
    for (size_t index = 0; index < count && index < SHIFTS_EVENTS_CAP; index++) {
        if (seen[index].shift.start_utc < query.from_utc || seen[index].shift.start_utc >= query.to_utc) continue;
        take(&seen[index], reading, &total);
    }
    return total;
}

static uint32_t next_undeclared(const undeclared_reading *reading, uint32_t after, uint32_t only, undeclared_total *total) {
    uint32_t person = next_person(after);
    while (person != 0u) {
        if (only == 0u || only == person) {
            *total = total_of(reading, person);
            if (total->shifts > 0u) return person;
        }
        person = next_person(person);
    }
    return 0;
}

static size_t tail_of(uint32_t person, const undeclared_total *total, char *tail) {
    char date[WORDS_DATE_BYTES + 1];
    int length;
    date[words_date_text(total->first_night, date, WORDS_DATE_BYTES)] = '\0';
    length = snprintf(tail, TAIL_CAP, "(%u): %llu %s %d:%02d; first %s", person, (unsigned long long)total->shifts,
                      total->shifts == 1u ? "shift," : "shifts,", total->worked / 60, total->worked % 60, date);
    return length > 0 ? (size_t)length : 0u;
}

static bool line_ends_with(const char *line, size_t length, const char *tail, size_t tail_length) {
    if (length < tail_length + 3u || line[0] != ' ' || line[1] != ' ') return false;
    return memcmp(line + length - tail_length, tail, tail_length) == 0 && line[length - tail_length - 1u] == ' ';
}

static bool person_line_holds(undeclared_reading *reading, const char *line, size_t length, uint32_t only) {
    char tail[TAIL_CAP];
    undeclared_total total;
    uint32_t person;
    if (length < 2u || line[0] != ' ' || line[1] != ' ') {
        reading->ended = true;
        return true;
    }
    person = next_undeclared(reading, reading->next, only, &total);
    reading->next = person;
    return person != 0u && line_ends_with(line, length, tail, tail_of(person, &total, tail));
}

static bool head_holds(undeclared_reading *reading, const char *line, size_t length, uint32_t only) {
    static const char lead[] = "Not declared in ";
    static const char none[] = "(shifts by people without a labour contract): none.";
    undeclared_total total;
    bool empty = next_undeclared(reading, 0, only, &total) == 0u;
    bool says_none = length >= sizeof none - 1u && memcmp(line + length - (sizeof none - 1u), none, sizeof none - 1u) == 0;
    if (length < sizeof lead - 1u || memcmp(line, lead, sizeof lead - 1u) != 0) return true;
    reading->started = true;
    return empty == says_none;
}

static void range_open(undeclared_reading *reading, const vf_case *current) {
    const staff_answered_report *answered = &current->answered;
    int32_t today = eutime_local_day(clamp_utc(current->now), VENUE_CALENDAR_UTC_OFFSET_S);
    bool fallback = answered->from_day == 0 && answered->to_day == 0;
    memset(reading, 0, sizeof *reading);
    reading->from_day = fallback ? eutime_month_first(today) : answered->from_day;
    reading->to_day = fallback ? eutime_month_next(reading->from_day) - 1 : answered->to_day;
}

static size_t line_length(core_str_t shown, size_t place) {
    size_t length = 0;
    while (place + length < shown.len && shown.ptr[place + length] != '\n') length++;
    return length;
}

static bool reading_done(const undeclared_reading *reading, uint32_t only) {
    undeclared_total total = {0, 0, 0};
    return reading->ended || !reading->started || next_undeclared(reading, reading->next, only, &total) == 0u;
}

bool vf_undeclared_text_holds(const vf_case *current, core_str_t shown, bool is_error) {
    static undeclared_reading reading;
    size_t place = 0;
    uint32_t only = current->answered.person;
    if (current->answered.call.ticket.tool != STAFF_TOOL_GET_LABOUR_REPORT || is_error || current->answered.offset != 0u) return true;
    range_open(&reading, current);
    while (place < shown.len && !reading.ended) {
        const char *line = shown.ptr + place;
        size_t length = line_length(shown, place);
        bool held = reading.started ? person_line_holds(&reading, line, length, only) : head_holds(&reading, line, length, only);
        if (!held) return false;
        place += length + 1u;
    }
    return reading_done(&reading, only);
}
