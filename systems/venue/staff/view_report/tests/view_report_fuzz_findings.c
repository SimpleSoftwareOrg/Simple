#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/staff/view_report/tests/view_report_fuzz.h"

enum { FINDINGS_TEXT_CAP = 8192, RULE_WORD_COUNT = 16, SECONDS_PER_DAY = 86400, SHOWN_DAYS = 84005, PERSON_DIGITS = 10 };

typedef struct findings_text {
    char bytes[FINDINGS_TEXT_CAP];
    size_t used;
} findings_text;

typedef struct findings_view {
    contracts_finding items[VIEW_REPORT_FINDINGS_CAP];
    size_t kept;
    int32_t today;
    int32_t tonight;
    int32_t from_day;
    int32_t to_day;
    uint32_t person;
    bool single;
} findings_view;

static const char *const rule_texts[RULE_WORD_COUNT] = {
    "UNKNOWN_RULE", "SHIFT_TOO_LONG",   "REST_SHORT", "WEEKLY_REST_SHORT", "WEEK_TOO_LONG",       "ABOVE_NORM",
    "BELOW_NORM",   "OUTSIDE_CONTRACT", "NO_MEDICAL", "NOT_REGISTERED",    "NOT_DECLARED",        "CIVIL_ON_SHIFT",
    "NOT_APPROVED", "TIMES_NOT_CONFIRMED", "APPROVED_LATE", "CHANGED_SINCE_APPROVAL"};
static const char *const weekdays[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

static void put_bytes(findings_text *text, const char *piece, size_t length) {
    if (length > FINDINGS_TEXT_CAP - text->used) length = FINDINGS_TEXT_CAP - text->used;
    memcpy(text->bytes + text->used, piece, length);
    text->used += length;
}

static void put(findings_text *text, const char *piece) {
    put_bytes(text, piece, strlen(piece));
}

static void put_date(findings_text *text, int32_t day) {
    char shown[WORDS_DATE_BYTES];
    put_bytes(text, shown, words_date_text(day, shown, sizeof shown));
}

static void put_month(findings_text *text, int32_t day) {
    char shown[WORDS_MONTH_BYTES];
    put_bytes(text, shown, words_month_text(day, shown, sizeof shown));
}

static void put_weekday(findings_text *text, int32_t day) {
    int32_t shown = day < 0 ? 0 : (day > SHOWN_DAYS ? SHOWN_DAYS : day);
    int32_t weekday = eutime_weekday(shown);
    put(text, weekdays[weekday < 0 || weekday > 6 ? 0 : weekday]);
}

static bool month_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_NOT_APPROVED || rule == CONTRACTS_RULE_APPROVED_LATE || rule == CONTRACTS_RULE_CHANGED_SINCE_APPROVAL;
}

static bool period_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_ABOVE_NORM || rule == CONTRACTS_RULE_BELOW_NORM;
}

static void put_period(findings_text *text, const contracts_finding *finding) {
    const staff_contract *contract = contracts_of(vr_book(), finding->person, finding->night);
    contracts_range period = {.from_day = finding->night, .to_day = finding->night};
    contracts_range found = {0, 0};
    if (contract != NULL && contracts_period(contract, finding->night, &found)) period = found;
    put(text, "period ");
    put_date(text, period.from_day);
    put(text, " to ");
    put_date(text, period.to_day);
}

static void put_finding(findings_text *text, const contracts_finding *finding) {
    char number[PERSON_DIGITS];
    int length = snprintf(number, sizeof number, "%u", (unsigned)finding->rule);
    put(text, rule_texts[finding->rule < RULE_WORD_COUNT ? finding->rule : 0]);
    put(text, " ");
    if (month_rule(finding->rule)) {
        put_month(text, finding->night);
    } else if (period_rule(finding->rule)) {
        put_period(text, finding);
    } else {
        put_weekday(text, finding->night);
        put(text, " ");
        put_date(text, finding->night);
    }
    put(text, " (rule ");
    put_bytes(text, number, length > 0 ? (size_t)length : 0u);
    put(text, ")");
}

static bool shown_now(const findings_view *view, const contracts_finding *finding) {
    if (finding->rule == CONTRACTS_RULE_TIMES_NOT_CONFIRMED) return finding->night < view->tonight;
    if (period_rule(finding->rule)) return finding->night < view->today;
    return true;
}

static int64_t clamped_now(int64_t now) {
    static const int64_t last_second = (int64_t)(SHOWN_DAYS + 1) * SECONDS_PER_DAY - 1;
    if (now < 0) return 0;
    return now > last_second ? last_second : now;
}

static void view_open(findings_view *view, const vf_case *current) {
    const staff_answered_report *answered = &current->answered;
    contracts_world world = vr_world();
    contracts_range window;
    contracts_found found = {.items = view->items, .cap = VIEW_REPORT_FINDINGS_CAP};
    size_t written;
    view->today = eutime_local_day(clamped_now(current->now), VENUE_CALENDAR_UTC_OFFSET_S);
    view->tonight = eutime_night(clamped_now(current->now), VENUE_CALENDAR_UTC_OFFSET_S);
    view->from_day = answered->from_day == 0 && answered->to_day == 0 ? eutime_month_first(view->today) : answered->from_day;
    view->to_day = answered->from_day == 0 && answered->to_day == 0 ? eutime_month_next(view->from_day) - 1 : answered->to_day;
    window = (contracts_range){.from_day = view->from_day, .to_day = view->to_day};
    written = contracts_findings(&world, &window, &found);
    view->kept = 0;
    for (size_t index = 0; index < written && index < VIEW_REPORT_FINDINGS_CAP; index++) {
        if (!shown_now(view, &view->items[index])) continue;
        view->items[view->kept] = view->items[index];
        view->kept++;
    }
}

static void expected_line(const findings_view *view, uint32_t person, bool with_months, findings_text *text) {
    bool any = false;
    text->used = 0;
    put(text, "Findings: ");
    for (size_t index = 0; index < view->kept; index++) {
        const contracts_finding *finding = &view->items[index];
        bool belongs = finding->person == person || (with_months && finding->person == 0 && month_rule(finding->rule));
        if (!belongs) continue;
        put(text, any ? ", " : "");
        put_finding(text, finding);
        any = true;
    }
    put(text, any ? "." : "none.");
}

static bool digit_value(char shown, uint32_t *digit) {
    static const char digits[] = "0123456789";
    for (uint32_t index = 0; index < 10u; index++) {
        if (digits[index] != shown) continue;
        *digit = index;
        return true;
    }
    return false;
}

static bool digits_before(const char *line, size_t close, uint32_t *person) {
    size_t open = close;
    uint32_t value = 0, digit = 0;
    while (open > 0u && digit_value(line[open - 1u], &digit)) open--;
    if (open == close || open == 0u || line[open - 1u] != '(' || close - open > PERSON_DIGITS) return false;
    for (size_t place = open; place < close && digit_value(line[place], &digit); place++) {
        if (value > (UINT32_MAX - digit) / 10u) return false;
        value = value * 10u + digit;
    }
    *person = value;
    return true;
}

static bool person_of_head(const char *line, size_t length, uint32_t *person) {
    if (length == 0u || line[0] == ' ') return false;
    for (size_t place = 0; place + 3u <= length; place++) {
        if (memcmp(line + place, "): ", 3u) == 0) return digits_before(line, place, person);
    }
    return false;
}

static bool line_holds(findings_view *view, const char *line, size_t length) {
    static findings_text expected;
    if (!view->single) (void)person_of_head(line, length, &view->person);
    if (length < 10u || memcmp(line, "Findings: ", 10u) != 0 || view->person == 0u) return true;
    expected_line(view, view->person, view->single, &expected);
    return expected.used == length && memcmp(expected.bytes, line, length) == 0;
}

static size_t line_length(core_str_t shown, size_t place) {
    size_t length = 0;
    while (place + length < shown.len && shown.ptr[place + length] != '\n') length++;
    return length;
}

bool vf_findings_text_holds(const vf_case *current, core_str_t shown, bool is_error) {
    static findings_view view;
    size_t place = line_length(shown, 0) + 1u;
    if (current->answered.call.ticket.tool != STAFF_TOOL_GET_LABOUR_REPORT || is_error || current->answered.offset != 0u) return true;
    view_open(&view, current);
    view.person = current->answered.person;
    view.single = view.person != 0u;
    while (place < shown.len) {
        size_t length = line_length(shown, place);
        if (!line_holds(&view, shown.ptr + place, length)) return false;
        place += length + 1u;
    }
    return true;
}
