#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/staff/view_report/tests/view_report_fuzz.h"

enum { COVER_TEXT_CAP = 16384, NUMBER_CAP = 32, HOURS_FROM = 12, LOAD_PER_HOUR = 45, SECONDS_DAY = 86400 };

typedef struct cover_text {
    char bytes[COVER_TEXT_CAP];
    size_t used;
} cover_text;

typedef struct cover_range {
    int32_t from;
    int32_t last;
    uint64_t offset;
} cover_range;

typedef struct cover_takings {
    uint64_t receipts;
    int64_t cents;
} cover_takings;

static const char *const short_days[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const char *const long_days[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
static const char *const failure_words[CONTRACTS_COVER_RULES] = {"presence", "load", "turnover"};
static const char *const register_words[CONTRACTS_REGISTERS] = {"bar", "door"};
static const char *const register_titles[CONTRACTS_REGISTERS] = {"Bar", "Door"};
static const char *const register_columns[CONTRACTS_REGISTERS] = {"Bar ", "Door"};

static void put_bytes(cover_text *text, const char *piece, size_t length) {
    if (length > COVER_TEXT_CAP - text->used) length = COVER_TEXT_CAP - text->used;
    memcpy(text->bytes + text->used, piece, length);
    text->used += length;
}

static void put(cover_text *text, const char *piece) {
    put_bytes(text, piece, strlen(piece));
}

static void put_unsigned(cover_text *text, uint64_t value) {
    char number[NUMBER_CAP];
    int length = snprintf(number, sizeof number, "%llu", (unsigned long long)value);
    put_bytes(text, number, length > 0 ? (size_t)length : 0u);
}

static void put_cents(cover_text *text, int64_t cents) {
    char number[NUMBER_CAP];
    uint64_t size = cents < 0 ? 0u - (uint64_t)cents : (uint64_t)cents;
    int length = snprintf(number, sizeof number, "%s%llu.%02llu", cents < 0 ? "-" : "", (unsigned long long)(size / 100u),
                          (unsigned long long)(size % 100u));
    put_bytes(text, number, length > 0 ? (size_t)length : 0u);
}

static void put_date(cover_text *text, int32_t day) {
    char shown[WORDS_DATE_BYTES];
    put_bytes(text, shown, words_date_text(day, shown, sizeof shown));
}

static size_t weekday_of(int32_t day) {
    int32_t weekday = eutime_weekday(day);
    return weekday < 0 || weekday > 6 ? 0u : (size_t)weekday;
}

static cover_takings takings_of(const contracts_cover *cover) {
    cover_takings takings = {0, 0};
    for (size_t hour = 0; hour < CONTRACTS_HOURS; hour++) {
        takings.receipts += cover->hours[hour].receipts;
        takings.cents += cover->hours[hour].cents;
    }
    return takings;
}

static bool cover_of(int32_t night, contracts_night_cover *cover) {
    contracts_world world = vr_world();
    if (contracts_coverage(&world, vr_money(), night, cover)) return true;
    memset(cover, 0, sizeof *cover);
    cover->night = night;
    return false;
}

static bool has_receipts(const contracts_night_cover *cover) {
    return takings_of(&cover->registers[0]).receipts + takings_of(&cover->registers[1]).receipts > 0u;
}

static bool any_fails(const contracts_night_cover *cover) {
    return cover->registers[0].fails != 0u || cover->registers[1].fails != 0u;
}

static bool any_incomplete(const contracts_night_cover *cover) {
    return cover->registers[0].incomplete != 0u || cover->registers[1].incomplete != 0u;
}

static void put_hour_label(cover_text *text, size_t hour) {
    char label[NUMBER_CAP];
    int length = snprintf(label, sizeof label, "%02zu:00", (hour + HOURS_FROM) % CONTRACTS_HOURS);
    put_bytes(text, label, length > 0 ? (size_t)length : 0u);
}

static void put_failures(cover_text *text, const contracts_night_cover *cover) {
    bool any = false;
    for (size_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        for (size_t rule = 0; rule < CONTRACTS_COVER_RULES; rule++) {
            uint8_t hour = cover->registers[reg].fail_hour[rule];
            if (hour == CONTRACTS_NO_HOUR) continue;
            put(text, any ? ", " : "");
            put(text, failure_words[rule]);
            put(text, " at ");
            put_hour_label(text, hour);
            put(text, " (");
            put(text, register_words[reg]);
            put(text, ")");
            any = true;
        }
    }
}

static void put_incomplete(cover_text *text, const contracts_night_cover *cover) {
    bool any = false;
    for (size_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        if (cover->registers[reg].incomplete == 0u) continue;
        put(text, any ? ", " : "");
        put(text, register_words[reg]);
        any = true;
    }
}

static void put_count(cover_text *text, uint64_t count, const char *one, const char *many) {
    put_unsigned(text, count);
    put(text, " ");
    put(text, count == 1u ? one : many);
}

static void put_register_takings(cover_text *text, const contracts_night_cover *cover, size_t reg) {
    cover_takings takings = takings_of(&cover->registers[reg]);
    put(text, " | ");
    put(text, register_words[reg]);
    put(text, " ");
    put_cents(text, takings.cents);
    put(text, " EUR ");
    put_unsigned(text, takings.receipts);
    put(text, " rc");
}

static void put_range_line(cover_text *text, const contracts_night_cover *cover) {
    put_date(text, cover->night);
    put(text, " ");
    put(text, short_days[weekday_of(cover->night)]);
    for (size_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) put_register_takings(text, cover, reg);
    put(text, " | ");
    if (any_fails(cover)) {
        put(text, "fails: ");
        put_failures(text, cover);
    } else if (any_incomplete(cover)) {
        put(text, "incomplete (");
        put_incomplete(text, cover);
        put(text, ")");
    } else {
        put(text, "ok");
    }
    put(text, "\n");
}

static uint64_t put_group(cover_text *text, const cover_range *range, bool failing, uint64_t *index) {
    contracts_night_cover cover;
    uint64_t shown = 0;
    for (int32_t night = range->from; night <= range->last; night++) {
        if (!cover_of(night, &cover) || !has_receipts(&cover) || any_fails(&cover) != failing) continue;
        *index += 1u;
        if (*index <= range->offset) continue;
        put_range_line(text, &cover);
        shown++;
    }
    return shown;
}

static void count_nights(const cover_range *range, uint64_t counts[3]) {
    contracts_night_cover cover;
    for (int32_t night = range->from; night <= range->last; night++) {
        if (!cover_of(night, &cover) || !has_receipts(&cover)) continue;
        counts[0]++;
        if (any_fails(&cover)) counts[1]++;
        if (!any_fails(&cover) && any_incomplete(&cover)) counts[2]++;
    }
}

static void put_range_head(cover_text *text, const cover_range *range) {
    uint64_t counts[3] = {0, 0, 0};
    count_nights(range, counts);
    put(text, "Coverage ");
    put_date(text, range->from);
    put(text, " to ");
    put_date(text, range->last);
    put(text, ": ");
    put_count(text, counts[0], "night", "nights");
    put(text, " with receipts, ");
    put_unsigned(text, counts[1]);
    put(text, " fail, ");
    put_unsigned(text, counts[2]);
    put(text, " incomplete.\n");
}

static void put_range(cover_text *text, const cover_range *range) {
    uint64_t index = 0;
    put_range_head(text, range);
    (void)put_group(text, range, true, &index);
    (void)put_group(text, range, false, &index);
}

static bool device_hidden(const venue_money_device *device, size_t reg, int32_t night) {
    uint8_t kind = reg == CONTRACTS_COVER_BAR ? BOOKS_REGISTER_BAR : BOOKS_REGISTER_DOOR;
    if (device->mirror != BOOKS_MIRROR_NONE || device->register_kind != kind) return false;
    return device->from_day <= night && (device->to_day == 0 || device->to_day >= night);
}

static void put_hidden(cover_text *text, size_t reg, int32_t night) {
    bool any = false;
    for (uint8_t device_id = 1; device_id <= VENUE_MONEY_DEVICES_CAP; device_id++) {
        const venue_money_device *device = venue_money_device_of(vr_money(), device_id);
        core_str_t label;
        if (device == NULL || !device_hidden(device, reg, night)) continue;
        if (!venue_money_device_active(vr_money(), device_id, eutime_month_first(night))) continue;
        label = venue_money_device_label(device);
        put(text, any ? ", " : "");
        put_bytes(text, label.ptr, label.len);
        any = true;
    }
    if (!any) put(text, "a fiscal device this system cannot see");
}

static void put_register_state(cover_text *text, const contracts_night_cover *cover, size_t reg) {
    put(text, register_titles[reg]);
    put(text, ": ");
    if (cover->registers[reg].fails != 0u) {
        put(text, "fails.\n");
    } else if (cover->registers[reg].incomplete != 0u) {
        put(text, "incomplete: sales on ");
        put_hidden(text, reg, cover->night);
        put(text, " are not visible here.\n");
    } else {
        put(text, "ok.\n");
    }
}

static void put_hour_verdict(cover_text *text, const contracts_hour *bucket) {
    uint64_t needed = ((uint64_t)bucket->receipts + LOAD_PER_HOUR - 1u) / LOAD_PER_HOUR;
    if (bucket->declared == 0u) {
        put(text, "presence: nobody declared\n");
    } else if (bucket->declared < needed) {
        put(text, "load: needs ");
        put_unsigned(text, needed);
        put(text, " declared\n");
    } else {
        put(text, "ok\n");
    }
}

static void put_hour(cover_text *text, size_t reg, size_t hour, const contracts_hour *bucket) {
    put(text, register_columns[reg]);
    put(text, " | ");
    put_hour_label(text, hour);
    put(text, " ");
    put_unsigned(text, bucket->receipts);
    put(text, " rc ");
    put_cents(text, bucket->cents);
    put(text, " | ");
    put_unsigned(text, bucket->declared);
    put(text, " declared");
    if (bucket->not_declared > 0u) {
        put(text, ", ");
        put_unsigned(text, bucket->not_declared);
        put(text, " not declared");
    }
    put(text, " | ");
    put_hour_verdict(text, bucket);
}

static void put_minutes(cover_text *text, uint32_t minutes) {
    char shown[NUMBER_CAP];
    int length = snprintf(shown, sizeof shown, "%u:%02u", minutes / 60u, minutes % 60u);
    put_bytes(text, shown, length > 0 ? (size_t)length : 0u);
}

static void put_turnover(cover_text *text, const contracts_cover *cover) {
    put(text, "Bar turnover per declared staff-hour: ");
    if (cover->turnover_per_staff_hour_cents < 0) {
        put(text, "none");
    } else {
        put_cents(text, cover->turnover_per_staff_hour_cents);
        put(text, " EUR");
    }
    put(text, " (");
    put_minutes(text, cover->declared_staff_minutes);
    put(text, " declared hours): ");
    put(text, cover->fail_hour[CONTRACTS_COVER_TURNOVER] == CONTRACTS_NO_HOUR ? "ok.\n" : "above 300.00 EUR.\n");
}

static void put_register(cover_text *text, const contracts_night_cover *cover, size_t reg) {
    const contracts_cover *held = &cover->registers[reg];
    if (takings_of(held).receipts == 0u) return;
    put_register_state(text, cover, reg);
    for (size_t hour = 0; hour < CONTRACTS_HOURS; hour++) {
        if (held->hours[hour].receipts > 0u) put_hour(text, reg, hour, &held->hours[hour]);
    }
    if (reg == CONTRACTS_COVER_BAR) put_turnover(text, held);
}

static void put_night_verdict(cover_text *text, const contracts_night_cover *cover) {
    for (size_t reg = 0; reg < CONTRACTS_REGISTERS; reg++) {
        cover_takings takings = takings_of(&cover->registers[reg]);
        put(text, reg == 0u ? "bar " : ", door ");
        put_cents(text, takings.cents);
        put(text, " EUR in ");
        put_count(text, takings.receipts, "receipt", "receipts");
    }
    put(text, ". ");
    if (any_fails(cover)) {
        put(text, "Fails: ");
        put_failures(text, cover);
    } else {
        put(text, any_incomplete(cover) ? "incomplete" : "ok");
    }
    put(text, ".\n");
}

static void put_night(cover_text *text, int32_t night) {
    contracts_night_cover cover;
    bool counted = cover_of(night, &cover);
    put(text, "Night ");
    put_date(text, night);
    put(text, " (");
    put(text, long_days[weekday_of(night)]);
    put(text, "): ");
    if (!has_receipts(&cover)) {
        put(text, "no receipts.\n");
        return;
    }
    put_night_verdict(text, &cover);
    if (!counted) return;
    put_register(text, &cover, CONTRACTS_COVER_BAR);
    put_register(text, &cover, CONTRACTS_COVER_DOOR);
    if (cover.clock_change != 0u) {
        put(text, "Hours are counted from 12:00; on this night an hour label is one off against the shift times.\n");
    }
}

static int64_t clamp_now(int64_t now) {
    static const int64_t last_second = (int64_t)(VIEW_REPORT_SHOWN_DAY_MAX + 1) * SECONDS_DAY - 1;
    if (now < 0) return 0;
    return now > last_second ? last_second : now;
}

static cover_range range_of_case(const vf_case *current) {
    const staff_answered_report *answered = &current->answered;
    cover_range range = {.from = answered->from_day, .last = answered->to_day == 0 ? answered->from_day : answered->to_day,
                      .offset = answered->offset};
    if (answered->from_day == 0 && answered->to_day == 0) {
        int32_t tonight = eutime_night(clamp_now(current->now), VENUE_CALENDAR_UTC_OFFSET_S);
        range.from = tonight - VIEW_REPORT_DEFAULT_NIGHTS;
        range.last = tonight - 1;
    }
    return range;
}

bool vf_cover_text_holds(const vf_case *current, core_str_t shown, bool is_error) {
    static cover_text expected;
    const staff_answered_report *answered = &current->answered;
    cover_range range = range_of_case(current);
    if (is_error || answered->call.ticket.tool != STAFF_TOOL_GET_STAFF_COVERAGE) return true;
    expected.used = 0;
    if (answered->to_day == 0 && answered->from_day != 0) put_night(&expected, answered->from_day);
    else put_range(&expected, &range);
    return shown.len == expected.used && memcmp(shown.ptr, expected.bytes, shown.len) == 0;
}
