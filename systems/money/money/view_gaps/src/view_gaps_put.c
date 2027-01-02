#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_gaps/src/view_gaps_part.h"

enum {
    VIEW_GAPS_LINK_BYTES = 32,
    VIEW_GAPS_HUNDREDTHS_PER_QUARTER = 100 / MONEY_COSTS_QUARTERS,
    VIEW_GAPS_EVENT_CANCELLED = 3,
    VIEW_GAPS_NAME_BYTES = MONEY_VENUE_TEXT + 1,
    VIEW_GAPS_JOINED_BYTES = MONEY_VENUE_TEXT * 2 + 16,
    VIEW_GAPS_HINT_BYTES = 48
};

static const int64_t view_gaps_cents_most = 9007199254740991;

void view_gaps_put_words(rows *builder, uint8_t key, const char *words) {
    rows_text(builder, key, core_str_from_cstr(words));
}

void view_gaps_put_cents(rows *builder, uint8_t key, int64_t cents) {
    if (cents < -view_gaps_cents_most || cents > view_gaps_cents_most) return;
    rows_cents(builder, key, cents);
}

void view_gaps_put_hundredths(rows *builder, uint8_t key, uint64_t quarters) {
    uint64_t quarters_most = (uint64_t)view_gaps_cents_most / VIEW_GAPS_HUNDREDTHS_PER_QUARTER;
    if (quarters > quarters_most) return;
    rows_unsigned(builder, key, quarters * VIEW_GAPS_HUNDREDTHS_PER_QUARTER);
}

void view_gaps_put_switch(rows *builder, uint8_t key, bool holds) {
    rows_unsigned(builder, key, holds ? 1u : 0u);
}

static uint32_t view_gaps_stored_lines(const costs_book *book) {
    return book->n_lines < COSTS_LINES_CAP ? book->n_lines : COSTS_LINES_CAP;
}

void view_gaps_put_line_name(rows *builder, const costs_book *book, uint8_t key, uint32_t line) {
    if (line == 0 || line > view_gaps_stored_lines(book)) return;
    const costs_line *said = &book->line[line - 1u];
    uint16_t written = said->name_bytes < MONEY_COSTS_NAME_MAX ? said->name_bytes : MONEY_COSTS_NAME_MAX;
    if (written == 0) return;
    rows_text(builder, key, (core_str_t){said->name, written});
}

uint8_t view_gaps_unit_of(const costs_book *book, const costs_gap *gap) {
    if (gap->kind != COSTS_GAP_LINE || gap->n_lines == 0 || !gap->priced) return VIEW_GAPS_UNIT_NONE;
    uint32_t line = gap->line[0];
    if (line == 0 || line > view_gaps_stored_lines(book)) return VIEW_GAPS_UNIT_NONE;
    uint8_t how = book->line[line - 1u].how;
    if (how == MONEY_COSTS_PER_HOUR) return VIEW_GAPS_UNIT_HOURS;
    if (how == MONEY_COSTS_PER_PERSON_NIGHT || how == MONEY_COSTS_PER_PERSON_EVENT) return VIEW_GAPS_UNIT_PEOPLE;
    return VIEW_GAPS_UNIT_NONE;
}

static bool view_gaps_event_before(const money_venue_event *candidate, const money_venue_event *held) {
    if (candidate->core.start_utc != held->core.start_utc) return candidate->core.start_utc < held->core.start_utc;
    return memcmp(candidate->core.event_id, held->core.event_id, MONEY_VENUE_ID_BYTES) < 0;
}

static bool view_gaps_event_shown(const money_venue_event *event, int32_t day) {
    if (event == NULL || event->core.brand == 0 || event->core.status == VIEW_GAPS_EVENT_CANCELLED) return false;
    return money_venue_event_night(event) == day;
}

void view_gaps_put_event_name(rows *builder, const money_venue_venue *venue, int32_t day) {
    const money_venue_event *first = NULL;
    char shown[VIEW_GAPS_NAME_BYTES];
    core_buf_t out;
    size_t length = 0;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *event = money_venue_event_at(venue, index);
        if (view_gaps_event_shown(event, day) && (first == NULL || view_gaps_event_before(event, first))) first = event;
    }
    if (first == NULL || !core_buf_init(&out, shown, sizeof shown)) return;
    while (length < MONEY_VENUE_TEXT && first->name[length] != '\0') length++;
    if (length == 0) return;
    core_buf_put(&out, first->name, length);
    rows_text(builder, VIEW_GAPS_KEY_NAME, core_buf_str(&out));
}

void view_gaps_put_month_link(rows *builder, uint8_t key, int32_t first, const char *prefix) {
    char month[WORDS_MONTH_BYTES];
    char link[VIEW_GAPS_LINK_BYTES];
    core_buf_t out;
    size_t length = words_month_text(first, month, sizeof month);
    if (length != WORDS_MONTH_BYTES || !core_buf_init(&out, link, sizeof link)) return;
    core_buf_put_str(&out, core_str_from_cstr(prefix));
    core_buf_put(&out, month, length);
    rows_text(builder, key, core_buf_str(&out));
}

static void view_gaps_put_raw_event(core_buf_t *out, const money_venue_event *event) {
    size_t length = 0u;
    if (event == NULL) return;
    while (length < MONEY_VENUE_TEXT && event->name[length] != '\0') length++;
    core_buf_put(out, event->name, length);
}

static void view_gaps_note_event(const money_venue_event *event, const money_venue_event **first,
                                 const money_venue_event **second) {
    if (*first == NULL || view_gaps_event_before(event, *first)) {
        *second = *first;
        *first = event;
        return;
    }
    if (*second == NULL || view_gaps_event_before(event, *second)) *second = event;
}

static uint32_t view_gaps_scan_night_events(const money_venue_venue *venue, int32_t day,
                                            const money_venue_event **first, const money_venue_event **second) {
    uint32_t count = 0u;
    *first = NULL;
    *second = NULL;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *event = money_venue_event_at(venue, index);
        if (!view_gaps_event_shown(event, day)) continue;
        count++;
        view_gaps_note_event(event, first, second);
    }
    return count;
}

enum { VIEW_GAPS_NAMED_EVENTS = 2 };

static void view_gaps_put_night_name(rows *builder, const money_venue_venue *venue, int32_t day) {
    const money_venue_event *first = NULL;
    const money_venue_event *second = NULL;
    uint32_t count = view_gaps_scan_night_events(venue, day, &first, &second);
    char shown[VIEW_GAPS_JOINED_BYTES];
    core_buf_t out;
    if (count == 0u || !core_buf_init(&out, shown, sizeof shown)) return;
    view_gaps_put_raw_event(&out, first);
    if (count == VIEW_GAPS_NAMED_EVENTS) {
        core_buf_put_str(&out, core_str_from_cstr(", "));
        view_gaps_put_raw_event(&out, second);
    } else if (count > VIEW_GAPS_NAMED_EVENTS) {
        core_buf_put_str(&out, core_str_from_cstr(" and "));
        core_buf_put_u64(&out, count - 1u);
        core_buf_put_str(&out, core_str_from_cstr(" more"));
    }
    if (core_buf_len(&out) > 0u && !core_buf_overflow(&out)) rows_text(builder, VIEW_GAPS_KEY_NAME, core_buf_str(&out));
}

static void view_gaps_put_quarters(core_buf_t *out, uint64_t quarters) {
    static const char *const parts[MONEY_COSTS_QUARTERS] = {"", ".25", ".5", ".75"};
    core_buf_put_u64(out, quarters / MONEY_COSTS_QUARTERS);
    core_buf_put_str(out, core_str_from_cstr(parts[quarters % MONEY_COSTS_QUARTERS]));
}

static void view_gaps_put_hint_day(core_buf_t *out, int32_t since_day, bool fractional) {
    char day_text[WORDS_DAY_BYTES];
    size_t day_len = 0u;
    if (since_day > 0 && since_day <= WORDS_LAST_DAY) day_len = words_day_text(since_day, day_text, sizeof day_text);
    if (day_len == 0u) return;
    if (fractional) core_buf_put_str(out, core_str_from_cstr(", "));
    core_buf_put_str(out, core_str_from_cstr("as on "));
    core_buf_put(out, day_text, day_len);
}

void view_gaps_put_night_hint(rows *builder, const costs_fit_suggestion *sug, bool fractional, const char *unit_word) {
    char hint[VIEW_GAPS_HINT_BYTES];
    core_buf_t out;
    if (!core_buf_init(&out, hint, sizeof hint)) return;
    if (fractional) {
        view_gaps_put_quarters(&out, sug->number);
        core_buf_put_char(&out, ' ');
        core_buf_put_str(&out, core_str_from_cstr(unit_word));
    }
    view_gaps_put_hint_day(&out, sug->since_day, fractional);
    if (core_buf_len(&out) > 0u && !core_buf_overflow(&out)) rows_text(builder, VIEW_GAPS_KEY_HINT, core_buf_str(&out));
}

void view_gaps_put_night_start(rows *builder, const costs_fit_ask *ask, const char *unit_word) {
    costs_fit_suggestion sug = costs_gaps_suggest(ask);
    bool by_money = strcmp(unit_word, "money") == 0;
    bool fractional = !by_money && sug.number % MONEY_COSTS_QUARTERS != 0u;
    if (!sug.known) return;
    if (by_money) view_gaps_put_cents(builder, VIEW_GAPS_KEY_AMOUNT, sug.cents);
    else if (!fractional) rows_unsigned(builder, VIEW_GAPS_KEY_NUMBER, sug.number / MONEY_COSTS_QUARTERS);
    view_gaps_put_night_hint(builder, &sug, fractional, unit_word);
}

void view_gaps_put_name(rows *builder, const view_gaps_sheet_read *read, const costs_gap *gap, const view_gaps_span *span) {
    if (gap->kind == COSTS_GAP_NIGHT) {
        if (span->count > 0) view_gaps_put_night_name(builder, read->venue, span->first_day);
        return;
    }
    if (gap->kind == COSTS_GAP_CREW) {
        if (span->count > 0) view_gaps_put_event_name(builder, read->venue, span->first_day);
        return;
    }
    if (gap->n_lines > 0) view_gaps_put_line_name(builder, read->book, VIEW_GAPS_KEY_NAME, gap->line[0]);
}
