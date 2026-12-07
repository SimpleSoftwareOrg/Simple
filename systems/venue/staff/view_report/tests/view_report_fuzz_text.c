#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/tests/view_report_fuzz.h"

enum { RULE_NAMES = 16, MONTH_TEXT = 7, DATE_TEXT = 10, WEEK_LAST = 6, RULE_DIGITS = 3, SHIFTS_SEEN = 64, NIGHT_AT = 6 };

typedef struct vf_line {
    const char *start;
    size_t length;
} vf_line;

typedef struct vf_range {
    int32_t from_day;
    int32_t to_day;
} vf_range;

typedef struct vf_week {
    int64_t worked;
    int64_t converted;
    int32_t monday;
    bool open;
} vf_week;

typedef struct vf_block {
    int64_t converted[SHIFTS_SEEN];
    int32_t night[SHIFTS_SEEN];
    int64_t person;
    uint32_t shifts;
    bool whole;
} vf_block;

typedef struct vf_reading {
    vf_range range;
    vf_week week;
    vf_block block;
    bool from_top;
} vf_reading;

static const char *const rule_names[RULE_NAMES] = {
    "UNKNOWN_RULE", "SHIFT_TOO_LONG",   "REST_SHORT", "WEEKLY_REST_SHORT", "WEEK_TOO_LONG",       "ABOVE_NORM",
    "BELOW_NORM",   "OUTSIDE_CONTRACT", "NO_MEDICAL", "NOT_REGISTERED",    "NOT_DECLARED",        "CIVIL_ON_SHIFT",
    "NOT_APPROVED", "TIMES_NOT_CONFIRMED", "APPROVED_LATE", "CHANGED_SINCE_APPROVAL"};

static bool next_line(core_str_t shown, size_t *place, vf_line *line) {
    size_t end = *place;
    if (*place >= shown.len) return false;
    while (end < shown.len && shown.ptr[end] != '\n') end++;
    line->start = shown.ptr + *place;
    line->length = end - *place;
    *place = end + 1u;
    return true;
}

static bool starts_with(const vf_line *line, const char *prefix) {
    size_t length = strlen(prefix);
    return line->length >= length && memcmp(line->start, prefix, length) == 0;
}

static size_t find_in(const vf_line *line, size_t from, const char *marker) {
    size_t length = strlen(marker);
    for (size_t place = from; place + length <= line->length; place++) {
        if (memcmp(line->start + place, marker, length) == 0) return place + length;
    }
    return SIZE_MAX;
}

static bool digit_of(char shown, int64_t *digit) {
    static const char digits[] = "0123456789";
    for (int64_t index = 0; index < 10; index++) {
        if (digits[index] != shown) continue;
        *digit = index;
        return true;
    }
    return false;
}

static bool digits_at(const vf_line *line, size_t *place, int64_t *value, size_t most) {
    size_t first = *place;
    int64_t digit = 0;
    *value = 0;
    while (*place < line->length && *place - first < most && digit_of(line->start[*place], &digit)) {
        *value = *value * 10 + digit;
        (*place)++;
    }
    return *place > first;
}

static bool minutes_after(const vf_line *line, const char *marker, int64_t *minutes) {
    size_t place = find_in(line, 0, marker);
    int64_t hours = 0, rest = 0;
    bool negative;
    if (place == SIZE_MAX) return false;
    negative = place < line->length && line->start[place] == '-';
    if (negative) place++;
    if (!digits_at(line, &place, &hours, 12u) || place >= line->length || line->start[place] != ':') return false;
    place++;
    if (!digits_at(line, &place, &rest, 2u)) return false;
    *minutes = negative ? -(hours * 60 + rest) : hours * 60 + rest;
    return true;
}

static int32_t day_at(const vf_line *line, size_t from, size_t length) {
    char copy[DATE_TEXT + 1];
    if (from + length > line->length) return 0;
    memcpy(copy, line->start + from, length);
    copy[length] = '\0';
    return length == MONTH_TEXT ? vr_month(copy) : vr_day(copy);
}

static bool range_of(const vf_line *head, vf_range *range) {
    static const char lead[] = "Labour report ";
    static const char joint[] = " to ";
    size_t first = sizeof lead - 1u, second = first + MONTH_TEXT + sizeof joint - 1u;
    int32_t last_month;
    if (!starts_with(head, lead) || head->length < first + MONTH_TEXT) return false;
    range->from_day = day_at(head, first, MONTH_TEXT);
    last_month = range->from_day;
    if (head->length >= second + MONTH_TEXT && memcmp(head->start + first + MONTH_TEXT, joint, sizeof joint - 1u) == 0) {
        last_month = day_at(head, second, MONTH_TEXT);
    }
    range->to_day = eutime_month_next(last_month) - 1;
    return range->from_day != 0 && last_month != 0;
}

static bool inside(const vf_range *range, int32_t from_day, int32_t to_day) {
    return from_day >= range->from_day && to_day <= range->to_day;
}

static bool week_total_holds(const vf_line *line, const vf_reading *reading) {
    int64_t worked = 0, converted = 0;
    const vf_week *week = &reading->week;
    if (!inside(&reading->range, week->monday, week->monday + WEEK_LAST)) return true;
    if (!minutes_after(line, "  week: ", &worked) || !minutes_after(line, " worked, ", &converted)) return false;
    return worked == week->worked && converted == week->converted;
}

static void shift_seen(vf_reading *reading, const vf_line *line, int64_t worked, int64_t converted) {
    vf_block *block = &reading->block;
    reading->week.worked += worked;
    reading->week.converted += converted;
    if (block->shifts >= SHIFTS_SEEN) {
        block->whole = false;
        return;
    }
    block->night[block->shifts] = day_at(line, NIGHT_AT, DATE_TEXT);
    block->converted[block->shifts] = converted;
    block->shifts++;
}

static bool week_line_holds(const vf_line *line, vf_reading *reading) {
    int64_t worked = 0, converted = 0;
    bool open = reading->week.open, held = true;
    if (starts_with(line, "Week ") && line->length == sizeof "Week " + DATE_TEXT) {
        reading->week = (vf_week){.monday = day_at(line, sizeof "Week " - 1u, DATE_TEXT), .open = true};
        return true;
    }
    if (starts_with(line, "  ") && minutes_after(line, " | worked ", &worked)) {
        if (!minutes_after(line, " | converted ", &converted)) return false;
        shift_seen(reading, line, worked, converted);
        return true;
    }
    if (open && starts_with(line, "  week: ")) held = week_total_holds(line, reading);
    reading->week.open = false;
    return held;
}

static bool name_at(const vf_line *line, size_t place, size_t word_end, int64_t rule) {
    const char *name = rule_names[rule > 0 && rule < RULE_NAMES ? rule : 0];
    size_t length = strlen(name);
    return word_end - 1u - place == length && memcmp(line->start + place, name, length) == 0;
}

static bool item_closed(const vf_line *line, size_t *place) {
    bool last;
    if (*place >= line->length) return false;
    if (line->start[*place] == '.') {
        last = *place + 1u == line->length;
        *place = line->length;
        return last;
    }
    if (*place + 2u > line->length || memcmp(line->start + *place, ", ", 2u) != 0) return false;
    *place += 2u;
    return true;
}

static bool finding_holds(const vf_line *line, size_t *place) {
    size_t word_end = find_in(line, *place, " ");
    size_t number_at = find_in(line, *place, "(rule ");
    int64_t rule = 0;
    if (word_end == SIZE_MAX || number_at == SIZE_MAX || !digits_at(line, &number_at, &rule, RULE_DIGITS)) return false;
    if (!name_at(line, *place, word_end, rule) || number_at >= line->length || line->start[number_at] != ')') return false;
    *place = number_at + 1u;
    return item_closed(line, place);
}

static bool findings_hold(const vf_line *line) {
    static const char lead[] = "Findings: ";
    size_t place = sizeof lead - 1u;
    if (!starts_with(line, lead) || starts_with(line, "Findings: none.")) return true;
    while (place < line->length) {
        if (!finding_holds(line, &place)) return false;
    }
    return true;
}

static uint32_t contracts_held_by(int64_t person) {
    const contracts_book *book = vr_book();
    uint32_t count = 0;
    if (book->n_contracts > CONTRACTS_CAP) return 0;
    for (uint32_t index = 0; index < book->n_contracts; index++) {
        if (book->contract[index].person == person) count++;
    }
    return count;
}

static void block_open(vf_reading *reading, int64_t person) {
    reading->block.shifts = 0;
    reading->block.person = person;
    reading->block.whole = reading->from_top && contracts_held_by(person) == 1u;
}

static void block_head(const vf_line *line, vf_reading *reading) {
    size_t close = find_in(line, 0, "): ");
    size_t open = close;
    int64_t person = 0;
    if (starts_with(line, " ") || close == SIZE_MAX || find_in(line, 0, " (") == SIZE_MAX) return;
    while (open > 0u && line->start[open - 1u] != '(') open--;
    if (!digits_at(line, &open, &person, 10u) || open + 3u != close) return;
    block_open(reading, person);
}

static bool period_holds(const vf_line *line, const vf_reading *reading) {
    int32_t from_day = day_at(line, sizeof "Period " - 1u, DATE_TEXT);
    int32_t to_day = day_at(line, sizeof "Period " + DATE_TEXT + 3u, DATE_TEXT);
    int64_t converted = 0, expected = 0;
    if (!starts_with(line, "Period ") || !reading->block.whole || !inside(&reading->range, from_day, to_day)) return true;
    if (!minutes_after(line, "), converted ", &converted)) return false;
    for (uint32_t index = 0; index < reading->block.shifts; index++) {
        int32_t night = reading->block.night[index];
        if (night >= from_day && night <= to_day) expected += reading->block.converted[index];
    }
    return converted == expected;
}

static bool line_holds(const vf_line *line, vf_reading *reading) {
    if (!findings_hold(line) || !week_line_holds(line, reading) || !period_holds(line, reading)) return false;
    if (starts_with(line, "Findings: ")) reading->block.whole = false;
    else block_head(line, reading);
    return true;
}

bool vf_report_text_holds(const vf_case *current, core_str_t shown, bool is_error) {
    static vf_reading reading;
    vf_line line;
    size_t place = 0;
    memset(&reading, 0, sizeof reading);
    if (current->answered.call.ticket.tool != STAFF_TOOL_GET_LABOUR_REPORT || is_error) return true;
    if (!next_line(shown, &place, &line) || !range_of(&line, &reading.range)) return true;
    reading.from_top = current->answered.offset == 0u;
    if (current->answered.person != 0u) block_open(&reading, current->answered.person);
    while (next_line(shown, &place, &line)) {
        if (!line_holds(&line, &reading)) return false;
    }
    return true;
}
