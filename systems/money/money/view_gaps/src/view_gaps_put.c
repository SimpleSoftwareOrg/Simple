#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_gaps/src/view_gaps_part.h"

enum {
    VIEW_GAPS_LINK_BYTES = 32,
    VIEW_GAPS_HUNDREDTHS_PER_QUARTER = 100 / MONEY_COSTS_QUARTERS,
    VIEW_GAPS_EVENT_CANCELLED = 3,
    VIEW_GAPS_NAME_BYTES = MONEY_VENUE_TEXT + 3,
    VIEW_GAPS_UTF8_MASK = 0xC0,
    VIEW_GAPS_UTF8_NEXT = 0x80
};

static const int64_t view_gaps_cents_most = 9007199254740991;
static const uint64_t view_gaps_quarters_most = 9007199254740991u / VIEW_GAPS_HUNDREDTHS_PER_QUARTER;

void view_gaps_put_words(rows *builder, uint8_t key, const char *words) {
    rows_text(builder, key, core_str_from_cstr(words));
}

void view_gaps_put_cents(rows *builder, uint8_t key, int64_t cents) {
    if (cents < -view_gaps_cents_most || cents > view_gaps_cents_most) return;
    rows_cents(builder, key, cents);
}

void view_gaps_put_hundredths(rows *builder, uint8_t key, uint64_t quarters) {
    if (quarters > view_gaps_quarters_most) return;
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
    if (gap->kind != COSTS_GAP_LINE || gap->n_lines == 0) return VIEW_GAPS_UNIT_NONE;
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

static size_t view_gaps_cut_length(const char *name) {
    size_t length = MONEY_VENUE_TEXT;
    while (length > 0 && name[length - 1u] != ' ') length--;
    while (length > 0 && name[length - 1u] == ' ') length--;
    if (length > 0) return length;
    length = MONEY_VENUE_TEXT - 1u;
    while (length > 0 && ((unsigned char)name[length] & VIEW_GAPS_UTF8_MASK) == VIEW_GAPS_UTF8_NEXT) length--;
    return length;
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
    core_buf_put(&out, first->name, length < MONEY_VENUE_TEXT ? length : view_gaps_cut_length(first->name));
    if (length == MONEY_VENUE_TEXT) core_buf_put_str(&out, core_str_from_cstr("\xE2\x80\xA6"));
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

void view_gaps_put_name(rows *builder, const view_gaps_sheet_read *read, const costs_gap *gap, const view_gaps_span *span) {
    if (gap->kind == COSTS_GAP_CREW) {
        if (span->count > 0) view_gaps_put_event_name(builder, read->venue, span->first_day);
        return;
    }
    if (gap->n_lines > 0) view_gaps_put_line_name(builder, read->book, VIEW_GAPS_KEY_NAME, gap->line[0]);
}
