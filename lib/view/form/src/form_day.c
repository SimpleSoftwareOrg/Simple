#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/view/form/form_read.h"
#include "lib/view/form/src/form_text.h"

enum {
    DECIMAL_BASE = 10,
    YEAR_SHORT_DIGITS = 2,
    YEAR_LONG_DIGITS = 4,
    PART_DIGITS = 2,
    ISO_BYTES = EUTIME_DAY_TEXT_BYTES,
    ISO_MONTH_PLACE = 5,
    ISO_DAY_PLACE = 8,
    CENTURY = 2000,
    YEAR_SHORT_LAST = 79,
    MINUTES_PER_HOUR = 60,
    HOURS_PER_DAY = 24,
    SECONDS_PER_MINUTE = 60,
    SECONDS_PER_DAY = 86400,
    REPEAT_SHIFT_S = 3600,
    CLOCK_DIGITS_MOST = 4
};

static const char day_unreadable[] = "Write a day, for example 31.12.2026.";
static const char day_missing[] = "There is no such day.";
static const char clock_unreadable[] = "Write a time, for example 22:00.";
static const char moment_unreadable[] = "Write a day and a time, for example 31.12.2026 22:00.";
static const char hour_skipped[] = "This hour does not exist in that night.";
static const char hour_twice[] = "This hour comes twice that night; the first one is meant.";

typedef struct form_run {
    uint32_t value;
    uint8_t digits;
} form_run;

typedef struct form_date {
    uint32_t year;
    uint32_t month;
    uint32_t day;
} form_date;

static form_run digits_at(core_str_t text, size_t *place) {
    form_run run = {0, 0};
    while (*place < text.len && form_digit_of(text.ptr[*place]) != FORM_NOT_DIGIT && run.digits <= YEAR_LONG_DIGITS) {
        run.value = run.value * DECIMAL_BASE + form_digit_of(text.ptr[*place]);
        run.digits++;
        *place += 1;
    }
    return run;
}

static bool sign_at(core_str_t text, size_t *place, char sign) {
    if (*place >= text.len || text.ptr[*place] != sign) return false;
    *place += 1;
    return true;
}

static bool short_part(form_run run) {
    return run.digits >= 1 && run.digits <= PART_DIGITS;
}

static bool date_dashed(core_str_t text, form_date *date) {
    size_t place = 0;
    form_run year = digits_at(text, &place);
    form_run month = {0, 0};
    form_run day = {0, 0};
    if (year.digits != YEAR_LONG_DIGITS || !sign_at(text, &place, '-')) return false;
    month = digits_at(text, &place);
    if (month.digits != PART_DIGITS || !sign_at(text, &place, '-')) return false;
    day = digits_at(text, &place);
    *date = (form_date){year.value, month.value, day.value};
    return day.digits == PART_DIGITS && place == text.len;
}

static bool date_dotted(core_str_t text, form_date *date) {
    size_t place = 0;
    form_run day = digits_at(text, &place);
    form_run month = {0, 0};
    form_run year = {0, 0};
    if (!short_part(day) || !sign_at(text, &place, '.')) return false;
    month = digits_at(text, &place);
    if (!short_part(month) || !sign_at(text, &place, '.')) return false;
    year = digits_at(text, &place);
    if (year.digits == YEAR_SHORT_DIGITS && year.value > YEAR_SHORT_LAST) return false;
    *date = (form_date){year.digits == YEAR_SHORT_DIGITS ? CENTURY + year.value : year.value, month.value, day.value};
    return (year.digits == YEAR_SHORT_DIGITS || year.digits == YEAR_LONG_DIGITS) && place == text.len;
}

static void digits_put(char *out, size_t count, uint32_t value) {
    for (size_t index = count; index > 0; index--) {
        out[index - 1] = form_digit_sign(value);
        value /= DECIMAL_BASE;
    }
}

static bool date_day(const form_date *date, int32_t *day) {
    char iso[ISO_BYTES];
    core_str_t text = {iso, sizeof iso};
    memset(iso, '-', sizeof iso);
    digits_put(iso, YEAR_LONG_DIGITS, date->year);
    digits_put(iso + ISO_MONTH_PLACE, PART_DIGITS, date->month);
    digits_put(iso + ISO_DAY_PLACE, PART_DIGITS, date->day);
    return eutime_day_from_text(text, day);
}

static form_rc day_of(core_str_t bare, int32_t *day, form_sentence *said) {
    form_date date = {0, 0, 0};
    if (!date_dashed(bare, &date) && !date_dotted(bare, &date)) return form_fault(said, day_unreadable);
    if (date.year < FORM_YEAR_FIRST || date.year > FORM_YEAR_LAST) return form_fault(said, day_unreadable);
    if (!date_day(&date, day)) return form_fault(said, day_missing);
    return FORM_READ;
}

form_rc form_read_day(core_str_t typed, bool required, int32_t *day, form_sentence *said) {
    core_str_t bare = {NULL, 0};
    int32_t found = 0;
    form_rc opened = form_open(typed, required, &bare, said);
    if (opened != FORM_READ) return opened;
    opened = day_of(bare, &found, said);
    if (opened == FORM_READ) *day = found;
    return opened;
}

static bool clock_parts(core_str_t text, uint32_t *hour, uint32_t *minute) {
    size_t place = 0;
    form_run first = digits_at(text, &place);
    form_run second = {0, 0};
    if (first.digits == CLOCK_DIGITS_MOST && place == text.len) {
        *hour = first.value / (DECIMAL_BASE * DECIMAL_BASE);
        *minute = first.value % (DECIMAL_BASE * DECIMAL_BASE);
        return true;
    }
    if (!short_part(first) || (!sign_at(text, &place, ':') && !sign_at(text, &place, '.'))) return false;
    second = digits_at(text, &place);
    *hour = first.value;
    *minute = second.value;
    return second.digits == PART_DIGITS && place == text.len;
}

static bool clock_of(core_str_t bare, uint32_t *minute) {
    uint32_t hours = 0;
    uint32_t minutes = 0;
    if (!clock_parts(bare, &hours, &minutes)) return false;
    if (hours >= HOURS_PER_DAY || minutes >= MINUTES_PER_HOUR) return false;
    *minute = hours * MINUTES_PER_HOUR + minutes;
    return true;
}

form_rc form_read_clock(core_str_t typed, bool required, uint32_t *minute, form_sentence *said) {
    core_str_t bare = {NULL, 0};
    form_rc opened = form_open(typed, required, &bare, said);
    if (opened != FORM_READ) return opened;
    return clock_of(bare, minute) ? FORM_READ : form_fault(said, clock_unreadable);
}

static bool wall_is(int64_t utc, int32_t base_offset_s, int64_t wall) {
    return utc + eutime_offset_s(utc, base_offset_s) == wall;
}

static form_rc moment_found(int64_t found, int64_t wall, int32_t base_offset_s, form_sentence *said) {
    if (!wall_is(found, base_offset_s, wall)) return form_fault(said, hour_skipped);
    if (wall_is(found + REPEAT_SHIFT_S, base_offset_s, wall)) form_note(said, hour_twice);
    return FORM_READ;
}

form_rc form_moment_at(const form_wall *local, int32_t base_offset_s, int64_t *utc, form_sentence *said) {
    int32_t second = 0;
    int64_t found = 0;
    said->text[0] = '\0';
    if (local->minute >= HOURS_PER_DAY * MINUTES_PER_HOUR) return form_fault(said, clock_unreadable);
    if (local->minute > INT32_MAX / SECONDS_PER_MINUTE) return form_fault(said, clock_unreadable);
    second = (int32_t)local->minute * SECONDS_PER_MINUTE;
    found = eutime_local_to_utc(local->day, second, base_offset_s);
    if (moment_found(found, (int64_t)local->day * SECONDS_PER_DAY + second, base_offset_s, said) != FORM_READ) {
        return FORM_FAULT;
    }
    *utc = found;
    return FORM_READ;
}

static bool moment_split(core_str_t bare, core_str_t *day, core_str_t *clock) {
    size_t place = 0;
    while (place < bare.len && form_unit_at(bare, place).sign == FORM_SIGN_KEPT) place++;
    if (place == bare.len) return false;
    *day = (core_str_t){bare.ptr, place};
    *clock = form_trimmed((core_str_t){bare.ptr + place, bare.len - place});
    return true;
}

static form_rc moment_of(core_str_t bare, int32_t base_offset_s, int64_t *utc, form_sentence *said) {
    core_str_t day_text = {NULL, 0};
    core_str_t clock_text = {NULL, 0};
    form_wall local = {0, 0};
    form_rc found = FORM_FAULT;
    if (!moment_split(bare, &day_text, &clock_text)) return form_fault(said, moment_unreadable);
    found = day_of(day_text, &local.day, said);
    if (found != FORM_READ) return found;
    if (!clock_of(clock_text, &local.minute)) return form_fault(said, clock_unreadable);
    return form_moment_at(&local, base_offset_s, utc, said);
}

form_rc form_read_moment(core_str_t typed, const form_moment_rule *rule, int64_t *utc, form_sentence *said) {
    core_str_t bare = {NULL, 0};
    form_rc opened = form_open(typed, rule->required, &bare, said);
    if (opened != FORM_READ) return opened;
    return moment_of(bare, rule->base_offset_s, utc, said);
}
