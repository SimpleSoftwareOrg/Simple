#include <string.h>

#include "lib/fmt/jnum/jnum.h"
#include "systems/outside/d1/d1_row/src/d1_row_part.h"

enum { PARTY_MAX = 255, LETTERS = 26, STATUS_NAMES = 5, KIND_NAMES = 3, MS_PER_S = 1000 };

typedef struct row_place {
    d1_row *row;
    const d1_row_scope *scope;
} row_place;

typedef bool (*decode_fn)(const row_place *place, const jpull_tok_t *tok);

static const char *const column_names[D1_ROW_COLS] = {
    "id",    "event", "tbl",    "party", "arrival", "status", "cancelled", "created", "updated", "lang",     "name", "phone",
    "email", "notes", "reason", "k",     "starts",  "ends",   "brand",     "series",  "extra",   "sold_out", "kind"};

static const char *const event_statuses[STATUS_NAMES] = {"draft", "published", "completed", "cancelled", "hidden"};
static const char small_letters[] = "abcdefghijklmnopqrstuvwxyz";
static const uint8_t brand_bits[D1_BRANDS_MAX] = {1, 2, 4, 8, 16, 32, 64, 128};
static const char *const event_kinds[KIND_NAMES] = {"party", "social", "education"};

static bool is_string(const jpull_tok_t *tok) { return tok->kind == JP_STRING && !tok->overlong; }

static uint8_t index_of(core_str_t text, const char *const *names, uint8_t count) {
    for (uint8_t index = 0; index < count; index++) {
        if (core_str_eq(text, core_str_from_cstr(names[index]))) return index;
    }
    return count;
}

static bool has_nul(core_str_t text) { return text.len > 0 && memchr(text.ptr, '\0', text.len) != NULL; }

static bool decode_id(const row_place *place, const jpull_tok_t *tok) {
    if (!is_string(tok) || !d1_text_uuid(tok->text, place->row->ident)) return false;
    return place->scope->family == D1_ROW_EVENT || !d1_text_all_zero(place->row->ident, D1_ID_BYTES);
}

static bool decode_event(const row_place *place, const jpull_tok_t *tok) {
    return is_string(tok) && d1_text_uuid(tok->text, place->row->event) && !d1_text_all_zero(place->row->event, D1_ID_BYTES);
}

static bool decode_tbl(const row_place *place, const jpull_tok_t *tok) {
    if (!is_string(tok) || tok->text.len < 1 || tok->text.len > D1_TABLE_BYTES || has_nul(tok->text)) return false;
    memcpy(place->row->table, tok->text.ptr, tok->text.len);
    return true;
}

static bool decode_party(const row_place *place, const jpull_tok_t *tok) {
    int64_t party;
    if (tok->kind != JP_NUMBER || tok->overlong || !jnum_to_i64(tok->text, &party)) return false;
    if (party < 1 || party > PARTY_MAX) return false;
    place->row->party = d1_row_small((uint64_t)party);
    return true;
}

static bool decode_arrival(const row_place *place, const jpull_tok_t *tok) {
    return is_string(tok) && d1_text_arrival(tok->text, &place->row->arrival_min);
}

static bool decode_status(const row_place *place, const jpull_tok_t *tok) {
    uint8_t found;
    if (!is_string(tok)) return false;
    if (place->scope->family == D1_ROW_EVENT) {
        found = index_of(tok->text, event_statuses, STATUS_NAMES);
        place->row->status = found;
        return found < STATUS_NAMES;
    }
    if (core_str_eq(tok->text, core_str_from_cstr("active"))) place->row->status = D1_ROW_STATUS_ACTIVE;
    if (core_str_eq(tok->text, core_str_from_cstr("cancelled"))) place->row->status = D1_ROW_STATUS_CANCELLED;
    return place->row->status != 0;
}

static bool decode_time(const jpull_tok_t *tok, int64_t *millis) {
    return is_string(tok) && d1_text_time_ms(tok->text, millis);
}

static bool decode_cancelled(const row_place *place, const jpull_tok_t *tok) {
    if (tok->kind == JP_NULL) return true;
    place->row->cancelled_set = decode_time(tok, &place->row->cancelled_ms) && place->row->cancelled_ms >= MS_PER_S;
    return place->row->cancelled_set;
}

static bool decode_created(const row_place *place, const jpull_tok_t *tok) {
    return decode_time(tok, &place->row->created_ms) && place->row->created_ms >= MS_PER_S;
}

static bool decode_updated(const row_place *place, const jpull_tok_t *tok) {
    return decode_time(tok, &place->row->updated_ms);
}

static bool decode_starts(const row_place *place, const jpull_tok_t *tok) {
    return decode_time(tok, &place->row->starts_ms);
}

static bool decode_ends(const row_place *place, const jpull_tok_t *tok) { return decode_time(tok, &place->row->ends_ms); }

static bool decode_key(const row_place *place, const jpull_tok_t *tok) {
    return is_string(tok) && d1_text_key_ms(tok->text, &place->row->key_ms);
}

static bool small_letter(char byte) { return memchr(small_letters, byte, LETTERS) != NULL; }

static bool decode_lang(const row_place *place, const jpull_tok_t *tok) {
    if (tok->overlong) return false;
    if (tok->kind == JP_STRING && tok->text.len == D1_ROW_LANG_BYTES && small_letter(tok->text.ptr[0]) &&
        small_letter(tok->text.ptr[1])) {
        memcpy(place->row->lang, tok->text.ptr, D1_ROW_LANG_BYTES);
    }
    return true;
}

static bool decode_name(const row_place *place, const jpull_tok_t *tok) {
    if (place->scope->family == D1_ROW_RESV) return d1_row_text_decode(place->row, tok, D1_ROW_GUEST);
    return d1_row_name_decode(place->row, tok);
}

static bool decode_phone(const row_place *place, const jpull_tok_t *tok) { return d1_row_text_decode(place->row, tok, D1_ROW_PHONE); }

static bool decode_email(const row_place *place, const jpull_tok_t *tok) { return d1_row_text_decode(place->row, tok, D1_ROW_EMAIL); }

static bool decode_notes(const row_place *place, const jpull_tok_t *tok) { return d1_row_text_decode(place->row, tok, D1_ROW_NOTES); }

static bool decode_reason(const row_place *place, const jpull_tok_t *tok) {
    return d1_row_text_decode(place->row, tok, D1_ROW_REASON);
}

static bool decode_brand(const row_place *place, const jpull_tok_t *tok) {
    uint8_t ident[D1_ID_BYTES];
    return is_string(tok) && d1_text_uuid(tok->text, ident) && d1_row_brand_slot(place->scope, ident, &place->row->brand);
}

static bool decode_series(const row_place *place, const jpull_tok_t *tok) {
    if (tok->kind == JP_NULL || (is_string(tok) && tok->text.len == 0)) return true;
    return is_string(tok) && d1_text_uuid(tok->text, place->row->series);
}

static void extra_piece(const row_place *place, core_str_t piece) {
    uint8_t ident[D1_ID_BYTES], slot;
    if (d1_text_uuid(piece, ident) && d1_row_brand_slot(place->scope, ident, &slot)) {
        place->row->extra |= brand_bits[slot - 1u];
    }
}

static bool decode_extra(const row_place *place, const jpull_tok_t *tok) {
    core_str_t rest, piece;
    if (tok->kind == JP_NULL) return true;
    if (!is_string(tok)) return false;
    rest = tok->text;
    for (bool more = true; more;) {
        more = core_str_split_once(rest, core_str_from_cstr(","), &piece, &rest);
        extra_piece(place, piece);
    }
    return true;
}

static bool decode_sold_out(const row_place *place, const jpull_tok_t *tok) {
    int64_t number;
    if (tok->overlong) return false;
    if (tok->kind == JP_TRUE) place->row->flags = 1;
    if (tok->kind == JP_NUMBER && jnum_to_i64(tok->text, &number) && number == 1) place->row->flags = 1;
    return true;
}

static bool decode_kind(const row_place *place, const jpull_tok_t *tok) {
    uint8_t found;
    if (tok->overlong) return false;
    found = tok->kind == JP_STRING ? index_of(tok->text, event_kinds, KIND_NAMES) : KIND_NAMES;
    found++;
    place->row->kind = found > KIND_NAMES ? 0 : found;
    return true;
}

static const decode_fn decoders[D1_ROW_COLS] = {
    decode_id,        decode_event,   decode_tbl,     decode_party, decode_arrival, decode_status,
    decode_cancelled, decode_created, decode_updated, decode_lang,  decode_name,    decode_phone,
    decode_email,     decode_notes,   decode_reason,  decode_key,   decode_starts,  decode_ends,
    decode_brand,     decode_series,  decode_extra,   decode_sold_out, decode_kind};

uint8_t d1_row_key(d1_row *row, uint32_t columns, core_str_t name) {
    uint8_t column = name.ptr == NULL ? D1_ROW_COL_NONE : index_of(name, column_names, D1_ROW_COLS);
    uint32_t mark;
    if (column == D1_ROW_COL_NONE || (columns & 1u << column) == 0) return D1_ROW_COL_NONE;
    mark = 1u << column;
    if ((row->seen & mark) != 0) row->bad |= mark;
    row->seen |= mark;
    return column;
}

void d1_row_value(d1_row *row, const d1_row_scope *scope, uint8_t column, const jpull_tok_t *tok) {
    row_place place = {row, scope};
    uint32_t mark;
    if (column >= D1_ROW_COLS) return;
    mark = 1u << column;
    if ((row->bad & mark) == 0 && tok->kind != JP_BEGIN_OBJ && tok->kind != JP_BEGIN_ARR &&
        decoders[column](&place, tok)) {
        row->good |= mark;
    } else {
        row->bad |= mark;
    }
}

bool d1_row_ok(const d1_row *row, uint8_t column) {
    uint32_t mark = 1u << column;
    return (row->good & mark) != 0 && (row->bad & mark) == 0;
}

bool d1_row_whole(const d1_row *row, uint32_t columns, uint32_t need) {
    return (row->seen & columns) == columns && (row->good & need) == need && (row->bad & need) == 0;
}
