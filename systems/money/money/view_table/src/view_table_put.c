#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/bytes.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_table/src/view_table_part.h"

enum {
    VIEW_TABLE_PREFIX_BYTES = 24,
    VIEW_TABLE_EVENT_CANCELLED = 3,
    VIEW_TABLE_UTF8_MASK = 0xC0,
    VIEW_TABLE_UTF8_NEXT = 0x80,
    VIEW_TABLE_ELLIPSIS_BYTES = 3,
    VIEW_TABLE_MIX_META_BYTES = 8,
    VIEW_TABLE_MIX_UNIT_AT = 4,
    VIEW_TABLE_MIX_VAT_AT = 5,
    VIEW_TABLE_MIX_LEN_AT = 6,
    VIEW_TABLE_HEAD_HEX_BYTES = 8,
    VIEW_TABLE_HEX_PAIR = 2,
    VIEW_TABLE_NIBBLE_BITS = 4,
    VIEW_TABLE_NIBBLE_MASK = 0x0F,
    VIEW_TABLE_SEED_BYTES = 8,
    VIEW_TABLE_SEED_COUNT_AT = 4
};

static const int64_t view_table_cents_most = 9007199254740991;

void view_table_put_words(rows *builder, uint8_t key, const char *words) {
    rows_text(builder, key, core_str_from_cstr(words));
}

void view_table_put_cents(rows *builder, uint8_t key, int64_t cents) {
    if (cents < -view_table_cents_most || cents > view_table_cents_most) return;
    rows_cents(builder, key, cents);
}

void view_table_put_switch(rows *builder, uint8_t key, bool holds) {
    rows_unsigned(builder, key, holds ? 1u : 0u);
}

void view_table_put_prefixed(rows *builder, const char *prefix, uint32_t number) {
    char text[VIEW_TABLE_PREFIX_BYTES];
    core_buf_t out;
    if (!core_buf_init(&out, text, sizeof text)) return;
    core_buf_put_str(&out, core_str_from_cstr(prefix));
    core_buf_put_u64(&out, number);
    rows_text(builder, VIEW_TABLE_KEY_ID, core_buf_str(&out));
}

void view_table_put_line_name_at(rows *builder, uint8_t key, const costs_book *book, uint32_t line) {
    if (line == 0 || line > view_table_stored_lines(book)) return;
    const costs_line *said = &book->line[line - 1u];
    uint16_t written = said->name_bytes < MONEY_COSTS_NAME_MAX ? said->name_bytes : MONEY_COSTS_NAME_MAX;
    if (written == 0) return;
    rows_text(builder, key, (core_str_t){said->name, written});
}

void view_table_put_line_name(rows *builder, const costs_book *book, uint32_t line) {
    view_table_put_line_name_at(builder, VIEW_TABLE_KEY_NAME, book, line);
}

static bool head_id_mix_line(const costs_book *book, const costs_gaps *gaps, uint32_t line, uint8_t digest[SHA256_BYTES]) {
    unsigned char chunk[SHA256_BYTES + VIEW_TABLE_MIX_META_BYTES + MONEY_COSTS_NAME_MAX];
    const costs_line *said = line > 0u && line <= view_table_stored_lines(book) ? &book->line[line - 1u] : NULL;
    if (said == NULL) return false;
    bool vat_known = gaps == NULL || view_table_line_vat_known(gaps, line);
    uint16_t written = said->name_bytes < MONEY_COSTS_NAME_MAX ? said->name_bytes : MONEY_COSTS_NAME_MAX;
    memcpy(chunk, digest, SHA256_BYTES);
    core_store_le32(chunk + SHA256_BYTES, line);
    chunk[SHA256_BYTES + VIEW_TABLE_MIX_UNIT_AT] = (unsigned char)view_table_sheet_unit(book, gaps, line)[0];
    chunk[SHA256_BYTES + VIEW_TABLE_MIX_VAT_AT] = vat_known ? 1u : 0u;
    core_store_le16(chunk + SHA256_BYTES + VIEW_TABLE_MIX_LEN_AT, written);
    if (written > 0u) memcpy(chunk + SHA256_BYTES + VIEW_TABLE_MIX_META_BYTES, said->name, written);
    return sha256_of(chunk, SHA256_BYTES + VIEW_TABLE_MIX_META_BYTES + written, digest);
}

static void head_id_hex(const uint8_t digest[SHA256_BYTES], char out[VIEW_TABLE_HEAD_ID_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    out[WORDS_DATE_BYTES] = '-';
    for (size_t index = 0u; index < VIEW_TABLE_HEAD_HEX_BYTES; index++) {
        size_t slot = WORDS_DATE_BYTES + 1u + index * VIEW_TABLE_HEX_PAIR;
        out[slot] = digits[(digest[index] >> VIEW_TABLE_NIBBLE_BITS) & VIEW_TABLE_NIBBLE_MASK];
        out[slot + 1u] = digits[digest[index] & VIEW_TABLE_NIBBLE_MASK];
    }
    out[VIEW_TABLE_HEAD_ID_BYTES - 1u] = '\0';
}

size_t view_table_night_id(int32_t day, const char head_id[VIEW_TABLE_HEAD_ID_BYTES], char out[VIEW_TABLE_HEAD_ID_BYTES]) {
    if (words_date_text(day, out, WORDS_DATE_BYTES) != WORDS_DATE_BYTES) return 0u;
    memcpy(out + WORDS_DATE_BYTES, head_id + WORDS_DATE_BYTES, VIEW_TABLE_HEAD_ID_BYTES - WORDS_DATE_BYTES);
    return VIEW_TABLE_HEAD_ID_BYTES - 1u;
}

static bool head_id_inputs_ok(const costs_book *book, const view_table_columns *columns, const char *out) {
    if (book == NULL || columns == NULL || out == NULL || columns->count > VIEW_TABLE_COLUMNS_MAX) return false;
    return columns->count == 0u || columns->line != NULL;
}

bool view_table_sheet_head_id(const costs_book *book, const view_table_columns *columns, char out[VIEW_TABLE_HEAD_ID_BYTES]) {
    uint8_t digest[SHA256_BYTES];
    unsigned char seed[VIEW_TABLE_SEED_BYTES];
    uint32_t day_bits = 0u;
    if (!head_id_inputs_ok(book, columns, out)) return false;
    if (words_date_text(columns->first, out, WORDS_DATE_BYTES) != WORDS_DATE_BYTES) return false;
    memcpy(&day_bits, &columns->first, sizeof day_bits);
    core_store_le32(seed, day_bits);
    core_store_le32(seed + VIEW_TABLE_SEED_COUNT_AT, columns->count);
    if (!sha256_of(seed, sizeof seed, digest)) return false;
    for (uint32_t col = 0u; col < columns->count; col++) {
        if (!head_id_mix_line(book, columns->gaps, columns->line[col], digest)) return false;
    }
    head_id_hex(digest, out);
    return true;
}

const char *view_table_unit(const costs_book *book, uint32_t line) {
    if (line == 0 || line > view_table_stored_lines(book)) return "money";
    uint8_t how = book->line[line - 1u].how;
    if (how == MONEY_COSTS_PER_HOUR) return "hours";
    if (how == MONEY_COSTS_PER_PERSON_NIGHT || how == MONEY_COSTS_PER_PERSON_EVENT) return "people";
    return "money";
}

static bool event_shown(const money_venue_event *event, int32_t day) {
    if (event == NULL || event->core.brand == 0 || event->core.status == VIEW_TABLE_EVENT_CANCELLED) return false;
    return money_venue_event_night(event) == day;
}

static int32_t event_order(const money_venue_event *left, const money_venue_event *right) {
    if (left->core.start_utc != right->core.start_utc) return left->core.start_utc < right->core.start_utc ? -1 : 1;
    int32_t compared = memcmp(left->core.event_id, right->core.event_id, MONEY_VENUE_ID_BYTES);
    return compared < 0 ? -1 : (compared > 0 ? 1 : 0);
}

static const money_venue_event *next_event(const money_venue_venue *venue, int32_t day, const money_venue_event *previous) {
    const money_venue_event *best = NULL;
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        const money_venue_event *event = money_venue_event_at(venue, index);
        if (!event_shown(event, day)) continue;
        if (previous != NULL && event_order(event, previous) <= 0) continue;
        if (best == NULL || event_order(event, best) < 0) best = event;
    }
    return best;
}

static size_t cut_utf8(const char *text, size_t limit) {
    size_t length = limit;
    while (length > 0 && ((unsigned char)text[length] & VIEW_TABLE_UTF8_MASK) == VIEW_TABLE_UTF8_NEXT) length--;
    return length;
}

static size_t cut_event(const char *name) {
    size_t length = MONEY_VENUE_TEXT;
    while (length > 0 && name[length - 1u] != ' ') length--;
    while (length > 0 && name[length - 1u] == ' ') length--;
    if (length > 0) return length;
    return cut_utf8(name, MONEY_VENUE_TEXT - 1u);
}

static bool append_event(core_buf_t *out, const money_venue_event *event, bool first) {
    static const char separator[] = ", ";
    size_t room = VIEW_TABLE_EVENT_NAME_BYTES - VIEW_TABLE_ELLIPSIS_BYTES;
    size_t length = 0;
    while (length < MONEY_VENUE_TEXT && event->name[length] != '\0') length++;
    if (length == 0) return false;
    size_t take = length < MONEY_VENUE_TEXT ? length : cut_event(event->name);
    size_t need = (first ? 0u : sizeof separator - 1u) + take + (length == MONEY_VENUE_TEXT ? VIEW_TABLE_ELLIPSIS_BYTES : 0u);
    if (core_buf_len(out) + need > room) return true;
    if (!first) core_buf_put_str(out, core_str_from_cstr(separator));
    core_buf_put(out, event->name, take);
    if (length == MONEY_VENUE_TEXT) core_buf_put_str(out, core_str_from_cstr("\xE2\x80\xA6"));
    return false;
}

static void finish_truncated(core_buf_t *out, char shown[VIEW_TABLE_EVENT_NAME_BYTES]) {
    size_t length = core_buf_len(out);
    if (length > VIEW_TABLE_EVENT_NAME_BYTES - VIEW_TABLE_ELLIPSIS_BYTES) {
        length = cut_utf8(shown, VIEW_TABLE_EVENT_NAME_BYTES - VIEW_TABLE_ELLIPSIS_BYTES);
    }
    core_buf_truncate(out, length);
    core_buf_put_str(out, core_str_from_cstr("\xE2\x80\xA6"));
}

void view_table_put_events(rows *builder, const money_venue_venue *venue, int32_t day) {
    char shown[VIEW_TABLE_EVENT_NAME_BYTES];
    core_buf_t out;
    const money_venue_event *previous = NULL;
    bool truncated = false;
    if (!core_buf_init(&out, shown, sizeof shown)) return;
    while (!truncated) {
        const money_venue_event *event = next_event(venue, day, previous);
        if (event == NULL) break;
        truncated = append_event(&out, event, core_buf_len(&out) == 0);
        previous = event;
    }
    if (truncated) finish_truncated(&out, shown);
    if (core_buf_len(&out) > 0) rows_text(builder, VIEW_TABLE_KEY_NAME, core_buf_str(&out));
}
