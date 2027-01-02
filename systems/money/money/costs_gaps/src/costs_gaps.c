#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/money/costs_gaps/src/costs_gaps_part.h"

enum { COSTS_GAPS_BASE = 10 };

int32_t costs_gaps_last(int32_t first) {
    int32_t next = first + COSTS_GAPS_SHORTEST;
    while (next - first < COSTS_MONTH_NIGHTS_CAP && !costs_month_start(next)) next++;
    return next - 1;
}

bool costs_gaps_line_skipped(const costs_book *book, uint32_t line, int32_t day) {
    if (line == 0 || line > book->n_lines || line > COSTS_LINES_CAP) return true;
    if (book->line[line - 1].how == MONEY_COSTS_PER_MONTH) return true;
    if (costs_comes_once(book, line) || costs_below_result(&book->line[line - 1])) return true;
    return costs_line_ended(book, line, day);
}

static bool counted_by_number(uint8_t how) {
    return how == MONEY_COSTS_PER_HOUR || how == MONEY_COSTS_PER_PERSON_NIGHT ||
           how == MONEY_COSTS_PER_PERSON_EVENT;
}

bool costs_gaps_priced(const costs_fit_ask *ask) {
    costs_fit_result fit;
    if (ask == NULL || ask->book == NULL || ask->line == 0u) return false;
    if (ask->line > ask->book->n_lines || ask->line > COSTS_LINES_CAP) return false;
    if (!counted_by_number(ask->book->line[ask->line - 1u].how)) return false;
    fit = costs_gaps_fit(ask);
    return fit.rate.from != COSTS_FIT_FROM_NONE && !fit.rate.two_amount &&
           !fit.rate.two_vat && !fit.rate.two_paid;
}

bool costs_gaps_is_crew(const costs_gaps_span *span, uint32_t line, int32_t day) {
    const costs_book *book = span->input->book;
    costs_fit_ask ask = {.book = book, .venue = span->input->venue, .line = line,
                         .day = day, .month_last = span->last};
    return book->line[line - 1u].how != MONEY_COSTS_SHARE_OF_DOOR &&
           costs_line_has_position(book, line, day) && costs_gaps_priced(&ask);
}

const costs_night_row *costs_gaps_row_of(const costs_night *night, uint32_t line) {
    for (uint32_t index = 0; index < night->n_rows; index++) {
        if (night->row[index].line == line) return &night->row[index];
    }
    return NULL;
}

bool costs_gaps_row_missing(const costs_night_row *row) {
    if (row == NULL || row->known) return false;
    if (row->from == COSTS_FROM_ENTRY || row->from == COSTS_FROM_BILL) return false;
    return row->why != COSTS_NIGHT_WHY_OVERFLOW;
}

uint32_t costs_gaps_first_day(uint32_t nights) {
    for (uint32_t offset = 0; offset < COSTS_MONTH_NIGHTS_CAP; offset++) {
        if ((nights & (1u << offset)) != 0u) return offset;
    }
    return 0;
}

uint32_t costs_gaps_series_match(const costs_night_scratch *gathered, const uint8_t series[MONEY_COSTS_ID_BYTES]) {
    if (costs_no_id(series)) return 1u;
    for (uint32_t index = 0; index < gathered->n_events; index++) {
        if (!gathered->cancelled[index] && costs_same_id(gathered->events[index].series, series)) return 1u;
    }
    return 0u;
}

static const char decimal_digits[] = "0123456789";

static size_t format_number(char digits[COSTS_GAP_KEY_BYTES], uint32_t number, bool two_digits) {
    char reversed[COSTS_GAP_KEY_BYTES];
    size_t written = 0;
    size_t count = 0;
    if (two_digits && number < COSTS_GAPS_BASE) {
        digits[count] = '0';
        count++;
    }
    do {
        reversed[written] = decimal_digits[number % COSTS_GAPS_BASE];
        written++;
        number /= COSTS_GAPS_BASE;
    } while (number != 0u && written < sizeof reversed);
    while (written != 0u && count < COSTS_GAP_KEY_BYTES) {
        written--;
        digits[count] = reversed[written];
        count++;
    }
    return count;
}

bool costs_gaps_event_missing(const costs_night_input *input, costs_month_scratch *scratch, uint32_t line) {
    const costs_night_row *row;
    if (input == NULL || scratch == NULL || input->book == NULL) return false;
    costs_night_reckon(input, &scratch->gathered, &scratch->reckoned);
    row = costs_gaps_row_of(&scratch->reckoned, line);
    return row == NULL || costs_gaps_row_missing(row);
}

enum { SEVERAL_EVENTS = 2 };

static bool has_several_events(const costs_gaps_span *span, int32_t day) {
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    uint32_t n_live = 0u;
    while (n_live < SEVERAL_EVENTS && costs_night_next_event(span->input->venue, day, &cursor, &met)) {
        if (!met.cancelled) n_live++;
    }
    return n_live == SEVERAL_EVENTS;
}

uint32_t costs_gaps_line_cost(const costs_gaps_span *span, uint32_t line, int32_t day) {
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    uint32_t count = 0u;
    if (span->input->book->line[line - 1u].how != MONEY_COSTS_PER_PERSON_EVENT) return 1u;
    if (!has_several_events(span, day)) return 1u;
    while (costs_night_next_event(span->input->venue, day, &cursor, &met)) {
        costs_night_input one = {.book = span->input->book, .venue = span->input->venue,
                                 .sales = span->input->sales, .picked = &span->scratch->picked,
                                 .day = day, .only_event = met.held.identity};
        if (met.cancelled || !costs_gaps_event_missing(&one, span->scratch, line)) continue;
        count++;
    }
    return count != 0u ? count : 1u;
}

void costs_gaps_key(char out[COSTS_GAP_KEY_BYTES], const char *prefix, uint32_t number, bool two_digits) {
    size_t len = strlen(prefix);
    char digits[COSTS_GAP_KEY_BYTES];
    size_t count;
    memset(out, 0, COSTS_GAP_KEY_BYTES);
    if (len >= COSTS_GAP_KEY_BYTES - 1u) return;
    memcpy(out, prefix, len);
    count = format_number(digits, number, two_digits);
    if (len + count >= COSTS_GAP_KEY_BYTES) count = COSTS_GAP_KEY_BYTES - 1u - len;
    memcpy(out + len, digits, count);
}

void costs_gaps_line_key(char out[COSTS_GAP_KEY_BYTES], uint32_t line, uint32_t first_offset, bool with_day) {
    char digits[COSTS_GAP_KEY_BYTES];
    size_t len;
    size_t count;
    costs_gaps_key(out, "line-", line, false);
    if (!with_day) return;
    len = strlen(out);
    count = format_number(digits, first_offset + 1u, true);
    if (len + 1u + count >= COSTS_GAP_KEY_BYTES) return;
    out[len] = '-';
    memcpy(out + len + 1u, digits, count);
}

static uint32_t night_count(uint32_t nights) {
    uint32_t total = 0;
    for (uint32_t offset = 0; offset < COSTS_MONTH_NIGHTS_CAP; offset++) {
        if ((nights & (1u << offset)) != 0u) total++;
    }
    return total;
}

static bool gap_before(const costs_gap *left, const costs_gap *right) {
    uint32_t left_nights = night_count(left->nights);
    uint32_t right_nights = night_count(right->nights);
    if (left_nights != right_nights) return left_nights > right_nights;
    if (left->kind != right->kind) return left->kind < right->kind;
    if (left->kind == COSTS_GAP_CREW || left->kind == COSTS_GAP_NIGHT) {
        return costs_gaps_first_day(left->nights) < costs_gaps_first_day(right->nights);
    }
    if (left->line[0] != right->line[0]) return left->line[0] < right->line[0];
    return costs_gaps_first_day(left->nights) < costs_gaps_first_day(right->nights);
}

void costs_gaps_insert(costs_gaps *out, const costs_gap *gap) {
    uint32_t pos = 0;
    uint32_t end;
    while (pos < out->count && !gap_before(gap, &out->gap[pos])) pos++;
    if (out->count < COSTS_GAPS_MAX) {
        end = out->count;
        out->count++;
    } else {
        out->left_out++;
        if (pos >= COSTS_GAPS_MAX) return;
        end = COSTS_GAPS_MAX - 1u;
    }
    while (end > pos) {
        out->gap[end] = out->gap[end - 1u];
        end--;
    }
    out->gap[pos] = *gap;
}

static bool month_fits(int32_t first) {
    return first >= 0 && first <= COSTS_GAPS_DAY_MAX && costs_month_start(first);
}

static bool begin_span(const costs_month_input *input, costs_month_scratch *scratch, costs_gaps *out, costs_gaps_span *span) {
    memset(out, 0, sizeof *out);
    if (input == NULL || scratch == NULL || input->book == NULL || input->venue == NULL || input->sales == NULL) return false;
    if (!month_fits(input->first) || input->tonight < input->first) return false;
    span->input = input;
    span->scratch = scratch;
    span->last = costs_gaps_last(input->first);
    span->upto = input->tonight - 1 < span->last ? input->tonight - 1 : span->last;
    costs_pick(input->book, input->first, span->last, &scratch->picked);
    return true;
}

void costs_gaps_find(const costs_month_input *input, costs_month_scratch *scratch, costs_gaps *out) {
    costs_gaps_span span;
    if (!begin_span(input, scratch, out, &span)) return;
    if (span.upto >= input->first) {
        costs_gaps_take_crew(&span, out);
        costs_gaps_take_lines(&span, out);
    }
    costs_gaps_take_bills(&span, out);
}

void costs_gaps_find_nights(const costs_month_input *input, costs_month_scratch *scratch, costs_gaps *out) {
    costs_gaps_span span;
    if (!begin_span(input, scratch, out, &span)) return;
    if (span.upto >= input->first) costs_gaps_take_nights(&span, out);
    costs_gaps_take_bills(&span, out);
}

static size_t key_len(const char key[COSTS_GAP_KEY_BYTES]) {
    size_t len = 0;
    while (len < COSTS_GAP_KEY_BYTES && key[len] != '\0') len++;
    return len;
}

const costs_gap *costs_gaps_named(const costs_gaps *gaps, core_str_t key) {
    uint32_t limit;
    if (gaps == NULL || key.len == 0 || key.len >= COSTS_GAP_KEY_BYTES) return NULL;
    limit = gaps->count < COSTS_GAPS_MAX ? gaps->count : COSTS_GAPS_MAX;
    for (uint32_t index = 0; index < limit; index++) {
        size_t len = key_len(gaps->gap[index].key);
        if (len == key.len && memcmp(gaps->gap[index].key, key.ptr, len) == 0) return &gaps->gap[index];
    }
    return NULL;
}
