#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/money/money/costs_fill/src/costs_fill_part.h"

enum { COSTS_FILL_FOOTER_ROOM = 160, COSTS_FILL_LINE_BYTES = 256, COSTS_FILL_MONTH_TEXT = 7 };

static const uint64_t costs_fill_seen_mask = UINT64_C(9007199254740991);
static const char costs_fill_stale_head[] =
    "Refused: not the newest state. Something changed meanwhile. New look:\n";

static bool row_replaces(const costs_fill_row *row) {
    return row->said.replaces != 0u && row->old != NULL && !row->unchanged;
}

static bool same_group_key(const costs_fill_row *left, const costs_fill_row *right) {
    if (left->line != right->line || left->how == MONEY_COSTS_PER_MONTH || right->how == MONEY_COSTS_PER_MONTH) return false;
    if (row_replaces(left) || row_replaces(right)) return false;
    return left->said.paid == right->said.paid && left->said.has_number == right->said.has_number && left->said.number == right->said.number;
}

static bool same_group(const costs_fill_row *left, const costs_fill_row *right) {
    if (!same_group_key(left, right)) return false;
    if (left->said.amount_cents != right->said.amount_cents || left->said.vat != right->said.vat) return false;
    return left->unchanged == right->unchanged && left->rate_nearest == right->rate_nearest && left->nearest_day == right->nearest_day;
}

static const char *unit_words(uint8_t how, uint32_t quarters) {
    bool one = quarters == MONEY_COSTS_QUARTERS;
    if (how == MONEY_COSTS_PER_HOUR) return one ? " hour" : " hours";
    if (how == MONEY_COSTS_PER_NIGHT) return one ? " night" : " nights";
    return one ? " person" : " people";
}

static void put_month(core_buf_t *text, int32_t first) {
    char date[16];
    core_buf_t tmp;
    CORE_BUF_START(&tmp, date);
    costs_words_day(&tmp, first);
    if (core_buf_len(&tmp) >= COSTS_FILL_MONTH_TEXT) core_buf_put(text, date, COSTS_FILL_MONTH_TEXT);
}

static void put_together(core_buf_t *text, const costs_fill_row *row, uint32_t count) {
    int64_t together = 0;
    costs_enter_amount(text, row->said.amount_cents);
    if (count == 1u) {
        costs_words_text(text, " EUR");
        return;
    }
    costs_words_text(text, " EUR each, ");
    if (__builtin_mul_overflow(row->said.amount_cents, (int64_t)count, &together)) {
        costs_words_text(text, "above limit");
    } else {
        costs_enter_amount(text, together);
        costs_words_text(text, " EUR together");
    }
}

static void put_group_tail(core_buf_t *text, const costs_fill_row *row) {
    costs_words_text(text, ", VAT ");
    costs_words_percent(text, row->said.vat);
    costs_words_paid(text, row->said.paid);
    if (row->rate_nearest) {
        costs_words_text(text, " (nearest rate from ");
        costs_words_day(text, row->nearest_day);
        costs_words_text(text, ")");
    }
    if (row->unchanged) costs_words_text(text, " (unchanged)");
    costs_words_text(text, ".");
}

static const char *span_word(uint8_t how, uint32_t count) {
    if (how == MONEY_COSTS_PER_PERSON_EVENT) return count == 1u ? " event: " : " events: ";
    return count == 1u ? " night: " : " nights: ";
}

static void put_replaced(core_buf_t *text, const costs_fill_row *row) {
    if (!row_replaces(row)) return;
    costs_words_text(text, " instead of ");
    costs_enter_amount(text, row->old->said.amount_cents);
    costs_words_text(text, " EUR");
}

static void put_monthly_body(core_buf_t *text, const costs_fill_call *call, const costs_fill_row *row) {
    costs_words_text(text, " for ");
    put_month(text, call->first);
    costs_words_text(text, ": ");
    costs_enter_amount(text, row->said.amount_cents);
    costs_words_text(text, " EUR");
    put_replaced(text, row);
}

static void put_group_body(core_buf_t *text, const costs_fill_call *call, const costs_fill_row *row, uint32_t count) {
    if (row->how == MONEY_COSTS_PER_MONTH) {
        put_monthly_body(text, call, row);
        return;
    }
    costs_words_text(text, " on ");
    costs_words_number(text, count);
    costs_words_text(text, span_word(row->how, count));
    if (row->said.has_number != 0u) {
        costs_words_quarters(text, row->said.number);
        costs_words_text(text, unit_words(row->how, row->said.number));
        costs_words_text(text, ", ");
    }
    put_together(text, row, count);
    put_replaced(text, row);
}

static bool put_group(costs_fill_call *call, const costs_fill_row *row, uint32_t count) {
    char piece[COSTS_FILL_LINE_BYTES];
    core_buf_t line;
    core_buf_t *text = call->work.text;
    CORE_BUF_START(&line, piece);
    costs_words_text(&line, "\n");
    core_buf_put_str(&line, costs_words_name(call->work.input->book, row->line));
    put_group_body(&line, call, row, count);
    put_group_tail(&line, row);
    if (core_buf_overflow(&line) || core_buf_len(text) + core_buf_len(&line) + COSTS_FILL_FOOTER_ROOM > text->cap) {
        return false;
    }
    core_buf_put_str(text, core_buf_str(&line));
    return true;
}

static uint32_t count_group(costs_fill_call *call, uint32_t start) {
    uint32_t count = 1u;
    call->state->rows[start].grouped = true;
    for (uint32_t next = start + 1u; next < call->count; next++) {
        if (call->state->rows[next].grouped || !same_group(&call->state->rows[start], &call->state->rows[next])) continue;
        call->state->rows[next].grouped = true;
        count++;
    }
    return count;
}

static void put_describe_head(costs_fill_call *call, const char *head) {
    core_buf_t *text = call->work.text;
    if (call->gap_is_night) {
        costs_fill_night_head(call, head);
        return;
    }
    core_buf_truncate(text, 0);
    if (head != NULL) costs_words_text(text, head);
    costs_words_text(text, "Costs for ");
    put_month(text, call->first);
    costs_words_text(text, ".");
}

void costs_fill_describe(costs_fill_call *call, const char *head) {
    core_buf_t *text = call->work.text;
    uint32_t shown = 0u;
    put_describe_head(call, head);
    for (uint32_t index = 0; index < call->count; index++) {
        uint32_t count;
        if (call->state->rows[index].grouped) continue;
        count = count_group(call, index);
        if (!put_group(call, &call->state->rows[index], count)) {
            costs_words_text(text, "\nMore rows left out of summary: ");
            costs_words_number(text, call->count - shown);
            costs_words_text(text, ".");
            return;
        }
        shown += count;
    }
    if (call->gap_is_night) costs_fill_night_open(call);
}

typedef struct digest_writer {
    unsigned char *out;
    size_t pos;
} digest_writer;

static void write_bytes(digest_writer *writer, const void *src, size_t len) {
    memcpy(writer->out + writer->pos, src, len);
    writer->pos += len;
}

static void write_u8(digest_writer *writer, uint8_t value) {
    writer->out[writer->pos] = value;
    writer->pos++;
}

static void write_le16(digest_writer *writer, uint16_t value) {
    core_store_le16(writer->out + writer->pos, value);
    writer->pos += sizeof value;
}

static void write_le32(digest_writer *writer, uint32_t value) {
    core_store_le32(writer->out + writer->pos, value);
    writer->pos += sizeof value;
}

static void write_le64(digest_writer *writer, uint64_t value) {
    core_store_le64(writer->out + writer->pos, value);
    writer->pos += sizeof value;
}

static void write_i16(digest_writer *writer, int16_t value) {
    uint16_t bits = 0u;
    memcpy(&bits, &value, sizeof bits);
    write_le16(writer, bits);
}

static void write_i32(digest_writer *writer, int32_t value) {
    uint32_t bits = 0u;
    memcpy(&bits, &value, sizeof bits);
    write_le32(writer, bits);
}

static void write_i64(digest_writer *writer, int64_t value) {
    uint64_t bits = 0u;
    memcpy(&bits, &value, sizeof bits);
    write_le64(writer, bits);
}

static void encode_row(unsigned char *out, const money_costs_entry_set *said) {
    digest_writer writer = {.out = out, .pos = 0u};
    write_le32(&writer, said->line);
    write_i32(&writer, said->day);
    write_bytes(&writer, said->event, MONEY_COSTS_ID_BYTES);
    write_i64(&writer, said->amount_cents);
    write_u8(&writer, said->has_number);
    write_le32(&writer, said->number);
    write_le16(&writer, said->vat);
    write_u8(&writer, said->paid);
    write_u8(&writer, said->state);
    write_le32(&writer, said->replaces);
}

static void encode_head(unsigned char *buf, const costs_fill_call *call) {
    static const char magic[] = "CF02";
    const costs_book *book = call->work.input->book;
    digest_writer writer = {.out = buf, .pos = 0u};
    write_bytes(&writer, magic, sizeof magic - 1u);
    write_le32(&writer, book->last_fact);
    write_le32(&writer, costs_entry_last(book));
    write_le32(&writer, call->write_count);
}

static void encode_event(unsigned char *out, const costs_night_event *met, int32_t day, uint8_t shift_count) {
    uint8_t status = met->held.calendar != NULL ? met->held.calendar->core.status : 0u;
    digest_writer writer = {.out = out, .pos = 0u};
    write_bytes(&writer, met->held.identity, MONEY_VENUE_ID_BYTES);
    write_bytes(&writer, met->held.series, MONEY_VENUE_ID_BYTES);
    write_i64(&writer, met->held.start_utc);
    write_i64(&writer, met->held.end_utc);
    write_u8(&writer, met->held.state);
    write_u8(&writer, met->cancelled ? 1u : 0u);
    write_u8(&writer, status);
    write_i32(&writer, day);
    write_u8(&writer, shift_count);
}

static void encode_shift(unsigned char *out, const money_venue_shifts_shift *shift) {
    digest_writer writer = {.out = out, .pos = 0u};
    write_u8(&writer, shift->position);
    write_u8(&writer, shift->slot);
    write_u8(&writer, shift->source);
    write_u8(&writer, shift->flags);
    write_le32(&writer, shift->person);
    write_i64(&writer, shift->start_utc);
    write_i64(&writer, shift->end_utc);
    write_i32(&writer, shift->pay_cents);
    write_i16(&writer, shift->start_offset);
    write_i16(&writer, shift->end_offset);
}

static bool day_already_mixed(const costs_fill_call *call, uint32_t index) {
    int32_t day = call->state->rows[index].day;
    for (uint32_t before = 0u; before < index; before++) {
        const costs_fill_row *prev = &call->state->rows[before];
        if (prev->how != MONEY_COSTS_PER_MONTH && prev->day == day) return true;
    }
    return false;
}

static bool mix_one_night(costs_fill_call *call, int32_t day, uint8_t digest[SHA256_BYTES]) {
    costs_fill_state *state = call->state;
    const money_venue_venue *venue = call->work.input->venue;
    costs_night_cursor cursor = {.step = 0u};
    while (costs_night_next_event(venue, day, &cursor, &state->seen_event)) {
        size_t count = money_venue_shifts_view(venue, &state->seen_event.held, state->seen_shifts, MONEY_VENUE_PER_EVENT);
        size_t total = SHA256_BYTES + COSTS_FILL_EVENT_BYTES;
        uint8_t shift_count = 0u;
        if (count > MONEY_VENUE_PER_EVENT) count = MONEY_VENUE_PER_EVENT;
        if (!core_narrow_u8(count, &shift_count)) return false;
        memcpy(state->seen_chain, digest, SHA256_BYTES);
        encode_event(state->seen_chain + SHA256_BYTES, &state->seen_event, day, shift_count);
        for (size_t idx = 0u; idx < count; idx++) {
            encode_shift(state->seen_chain + total, &state->seen_shifts[idx]);
            total += COSTS_FILL_SHIFT_BYTES;
        }
        if (!sha256_of(state->seen_chain, total, digest)) return false;
    }
    return true;
}

static bool mix_venue_nights(costs_fill_call *call, uint8_t digest[SHA256_BYTES]) {
    for (uint32_t index = 0u; index < call->count; index++) {
        const costs_fill_row *row = &call->state->rows[index];
        if (row->how == MONEY_COSTS_PER_MONTH || day_already_mixed(call, index)) continue;
        if (!mix_one_night(call, row->day, digest)) return false;
    }
    return true;
}

bool costs_fill_seen_of(costs_fill_call *call, int64_t *out) {
    unsigned char *buf = call->state->digest_buf;
    size_t offset = COSTS_FILL_DIGEST_HEAD;
    uint8_t digest[SHA256_BYTES];
    uint64_t value;
    encode_head(buf, call);
    for (uint32_t index = 0; index < call->count; index++) {
        if (call->state->rows[index].unchanged) continue;
        if (offset + COSTS_FILL_DIGEST_ROW > COSTS_FILL_DIGEST_BYTES) return false;
        encode_row(buf + offset, &call->state->rows[index].said);
        offset += COSTS_FILL_DIGEST_ROW;
    }
    if (!sha256_of(buf, offset, digest) || !mix_venue_nights(call, digest)) return false;
    value = core_load_le64(digest) & costs_fill_seen_mask;
    memcpy(out, &value, sizeof value);
    return true;
}

static uint32_t copy_changed(const costs_fill_call *call, uint32_t *first) {
    uint32_t written = 0u;
    *first = 0u;
    for (uint32_t index = 0; index < call->count; index++) {
        const costs_fill_row *row = &call->state->rows[index];
        if (row->unchanged) continue;
        if (written == 0u) *first = row->said.fact;
        call->work.plan->entries[written] = row->said;
        written++;
    }
    return written;
}

static void write_entries(costs_fill_call *call) {
    uint32_t first = 0u;
    uint32_t written = copy_changed(call, &first);
    call->work.plan->outcome = MONEY_OUTCOME_CHANGED;
    call->work.plan->kind = MONEY_COSTS_ENTRY_SET;
    call->work.plan->count = written;
    call->work.plan->tail = call->reason;
    costs_words_text(call->work.text, written == 1u ? "\nDone: entry " : "\nDone: entries ");
    costs_words_number(call->work.text, first);
    if (written > 1u) {
        costs_words_text(call->work.text, " to ");
        costs_words_number(call->work.text, first + written - 1u);
    }
    costs_words_text(call->work.text, ".");
}

static void put_seen_footer(costs_fill_call *call, int64_t current) {
    costs_words_text(call->work.text, "\nNothing is changed yet. To do it, call again with confirm true and seen ");
    costs_words_number(call->work.text, (uint64_t)current);
    costs_words_text(call->work.text, ".");
}

static void answer_look(costs_fill_call *call, int64_t current) {
    costs_fill_describe(call, NULL);
    call->work.plan->outcome = MONEY_OUTCOME_READ;
    call->work.plan->look.stands = true;
    call->work.plan->look.seen = current;
    call->work.plan->look.said_bytes = core_buf_len(call->work.text);
    put_seen_footer(call, current);
}

void costs_fill_settle(costs_fill_call *call, int64_t current) {
    if (!call->work.confirmed) {
        answer_look(call, current);
    } else if (!call->work.has_seen) {
        costs_ask_refuse(&call->work, "confirm needs seen, the number the look before gave. Nothing changed.");
    } else if (call->work.seen != current) {
        call->work.plan->outcome = MONEY_OUTCOME_REFUSED;
        call->work.plan->kind = 0;
        call->work.plan->count = 0;
        costs_fill_describe(call, costs_fill_stale_head);
        put_seen_footer(call, current);
    } else {
        costs_fill_describe(call, NULL);
        write_entries(call);
    }
}
