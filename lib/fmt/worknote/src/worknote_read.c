#include <string.h>

#include "lib/fmt/worknote/src/worknote_internal.h"

enum { LEVEL_NOTE = 1, LEVEL_LIST = 2, LEVEL_CLAIM = 3 };

enum { NAMES = 4, NOTE_NEEDS = 2, CLAIM_NEEDS = 3 };

static const worknote_field note_names[NAMES] = {WORKNOTE_WHAT, WORKNOTE_WHY, WORKNOTE_REJECTED, WORKNOTE_CLAIMS};
static const worknote_field claim_names[NAMES] = {WORKNOTE_SAYS, WORKNOTE_QUOTE, WORKNOTE_SOURCE, WORKNOTE_PLACE};

typedef struct slot {
    char *bytes;
    uint32_t *length;
    uint32_t most;
} slot;

static bool begins(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static uint32_t bit_of(worknote_field field) {
    return 1u << field;
}

static worknote_field named(core_str_t key, const worknote_field *names) {
    for (uint32_t index = 0; index < NAMES; index++) {
        if (core_str_eq(key, core_str_from_cstr(worknote_field_name(names[index])))) return names[index];
    }
    return WORKNOTE_WHOLE;
}

static worknote_field here(const worknote_reader *reader) {
    if (reader->depth == LEVEL_NOTE || reader->depth == LEVEL_LIST) return reader->field;
    return reader->depth == LEVEL_CLAIM && reader->field == WORKNOTE_CLAIMS ? reader->part : WORKNOTE_WHOLE;
}

static worknote_fault take_key(worknote_reader *reader, core_str_t key) {
    bool in_claim = reader->depth == LEVEL_CLAIM && reader->field == WORKNOTE_CLAIMS;
    worknote_field field;
    if (reader->depth != LEVEL_NOTE && !in_claim) return WORKNOTE_GOOD;
    field = named(key, in_claim ? claim_names : note_names);
    reader->part = in_claim ? field : WORKNOTE_WHOLE;
    if (!in_claim) reader->field = field;
    if (field == WORKNOTE_WHOLE) return WORKNOTE_GOOD;
    if ((reader->seen & bit_of(field)) != 0) return WORKNOTE_TWICE;
    reader->seen |= bit_of(field);
    return WORKNOTE_GOOD;
}

static slot short_slot(worknote_short *text) {
    return (slot){text->bytes, &text->length, WORKNOTE_SHORT};
}

static slot slot_of(worknote *note, worknote_field field) {
    worknote_claim *claim = &note->claims[note->claim_count == 0 ? 0 : note->claim_count - 1u];
    switch (field) {
    case WORKNOTE_WHAT: return (slot){note->what.bytes, &note->what.length, WORKNOTE_LONG};
    case WORKNOTE_WHY: return (slot){note->why.bytes, &note->why.length, WORKNOTE_LONG};
    case WORKNOTE_REJECTED: return short_slot(&note->rejected[note->rejected_count - 1u]);
    case WORKNOTE_SAYS: return short_slot(&claim->says);
    case WORKNOTE_QUOTE: return short_slot(&claim->quote);
    default: return short_slot(&claim->source);
    }
}

static worknote_fault take_text(const jpull_tok_t *token, worknote_field field, slot into) {
    worknote_fault fault;
    if (token->kind != JP_STRING) return WORKNOTE_WRONG_KIND;
    if (token->overlong || token->text.len > into.most) return WORKNOTE_TOO_LONG;
    fault = worknote_text_fault(token->text);
    if (fault != WORKNOTE_GOOD) return fault;
    if (field == WORKNOTE_SOURCE && !worknote_source_valid(token->text)) return WORKNOTE_BAD_SOURCE;
    memcpy(into.bytes, token->text.ptr, token->text.len);
    *into.length = token->text.len & UINT32_MAX;
    return WORKNOTE_GOOD;
}

static worknote_fault take_item(worknote_reader *reader, const jpull_tok_t *token, worknote *note) {
    if (reader->field == WORKNOTE_REJECTED) {
        if (note->rejected_count == WORKNOTE_REJECTED_MOST) return WORKNOTE_TOO_MANY;
        note->rejected_count++;
        return take_text(token, WORKNOTE_REJECTED, slot_of(note, WORKNOTE_REJECTED));
    }
    if (reader->field != WORKNOTE_CLAIMS) return WORKNOTE_GOOD;
    reader->part = WORKNOTE_WHOLE;
    if (note->claim_count == WORKNOTE_CLAIMS_MOST) return WORKNOTE_TOO_MANY;
    if (token->kind != JP_BEGIN_OBJ) return WORKNOTE_WRONG_KIND;
    note->claim_count++;
    reader->seen &= ~(bit_of(WORKNOTE_SAYS) | bit_of(WORKNOTE_QUOTE) | bit_of(WORKNOTE_SOURCE) | bit_of(WORKNOTE_PLACE));
    return WORKNOTE_GOOD;
}

static worknote_fault take_member(worknote_reader *reader, const jpull_tok_t *token, worknote *note) {
    worknote_field field = here(reader);
    if (field == WORKNOTE_WHOLE) return WORKNOTE_GOOD;
    if (field == WORKNOTE_REJECTED || field == WORKNOTE_CLAIMS) return token->kind == JP_BEGIN_ARR ? WORKNOTE_GOOD : WORKNOTE_WRONG_KIND;
    if (field != WORKNOTE_PLACE) return take_text(token, field, slot_of(note, field));
    if (token->kind != JP_NUMBER) return WORKNOTE_WRONG_KIND;
    return worknote_place_of(token->text, &note->claims[note->claim_count - 1u].place) ? WORKNOTE_GOOD : WORKNOTE_BAD_PLACE;
}

static worknote_fault take_value(worknote_reader *reader, const jpull_tok_t *token, worknote *note) {
    worknote_fault fault = WORKNOTE_GOOD;
    if (reader->depth == 0 && token->kind != JP_BEGIN_OBJ) return WORKNOTE_WRONG_KIND;
    if (reader->depth == LEVEL_LIST) fault = take_item(reader, token, note);
    else if (reader->depth != 0) fault = take_member(reader, token, note);
    if (fault == WORKNOTE_GOOD && begins(token->kind)) reader->depth++;
    return fault;
}

static worknote_fault need(worknote_reader *reader, const worknote_field *names, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if ((reader->seen & bit_of(names[index])) != 0) continue;
        if (reader->depth == 0) reader->field = names[index];
        else reader->part = names[index];
        return WORKNOTE_MISSING;
    }
    return WORKNOTE_GOOD;
}

static worknote_fault close_level(worknote_reader *reader) {
    reader->depth--;
    if (reader->depth == 0) return need(reader, note_names, NOTE_NEEDS);
    if (reader->depth != LEVEL_LIST || reader->field != WORKNOTE_CLAIMS) return WORKNOTE_GOOD;
    return need(reader, claim_names, CLAIM_NEEDS);
}

static worknote_fault take_token(worknote_reader *reader, const jpull_tok_t *token, worknote *note) {
    switch (token->kind) {
    case JP_ERROR: return token->err == JPULL_E_DEPTH ? WORKNOTE_TOO_DEEP : WORKNOTE_NOT_JSON;
    case JP_NEED_MORE: return WORKNOTE_NOT_JSON;
    case JP_KEY: return take_key(reader, token->text);
    case JP_END_OBJ:
    case JP_END_ARR: return close_level(reader);
    default: return take_value(reader, token, note);
    }
}

static worknote_field blamed(const worknote_reader *reader, worknote_fault fault) {
    if (fault == WORKNOTE_NOT_JSON || fault == WORKNOTE_TOO_DEEP) return WORKNOTE_WHOLE;
    if (reader->field == WORKNOTE_CLAIMS && reader->part != WORKNOTE_WHOLE) return reader->part;
    return reader->field;
}

static worknote_refusal walk(worknote_reader *reader, worknote *note) {
    jpull_tok_t token;
    for (size_t count = 0; count <= WORKNOTE_FILE_MOST + 1u; count++) {
        worknote_fault fault;
        if (jpull_next(&reader->parser, &token) == JP_END) return (worknote_refusal){WORKNOTE_GOOD, WORKNOTE_WHOLE};
        fault = take_token(reader, &token, note);
        if (fault != WORKNOTE_GOOD) return (worknote_refusal){fault, blamed(reader, fault)};
    }
    return (worknote_refusal){WORKNOTE_NOT_JSON, WORKNOTE_WHOLE};
}

worknote_refusal worknote_read(worknote_reader *reader, core_str_t file, worknote *note) {
    jpull_limits_t limits = {.max_depth = WORKNOTE_LEVELS, .max_string = SIZE_MAX, .skip_overlong = true};
    worknote_refusal refusal = {WORKNOTE_NOT_JSON, WORKNOTE_WHOLE};
    memset(note, 0, sizeof *note);
    memset(reader, 0, sizeof *reader);
    if (file.len > WORKNOTE_FILE_MOST) return (worknote_refusal){WORKNOTE_TOO_LONG, WORKNOTE_WHOLE};
    if (jpull_init(&reader->parser, reader->scratch, sizeof reader->scratch, &limits) && jpull_feed(&reader->parser, file, true)) {
        refusal = walk(reader, note);
    }
    if (refusal.fault != WORKNOTE_GOOD) memset(note, 0, sizeof *note);
    return refusal;
}
