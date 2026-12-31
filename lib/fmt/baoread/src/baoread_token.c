#include <stddef.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/baoread/src/baoread_internal.h"

enum { NUMBER_DIGITS = 9, NUMBER_BASE = 10 };

typedef enum place {
    PLACE_NONE = 0,
    PLACE_ROOT,
    PLACE_SEALED,
    PLACE_INITIALIZED,
    PLACE_AUTH,
    PLACE_TOKEN,
    PLACE_OUTER_DATA,
    PLACE_INNER_DATA,
    PLACE_VALUE,
    PLACE_ENTRY,
    PLACE_CURRENT,
    PLACE_VERSIONS,
    PLACE_ONE_VERSION,
    PLACE_DELETION,
    PLACE_DESTROYED
} place;

typedef struct step {
    const char *key;
    baoread_want want;
    place from;
    place next;
} step;

static const step STEPS[] = {
    {"sealed", BAOREAD_SEAL, PLACE_ROOT, PLACE_SEALED},
    {"initialized", BAOREAD_SEAL, PLACE_ROOT, PLACE_INITIALIZED},
    {"auth", BAOREAD_TOKEN, PLACE_ROOT, PLACE_AUTH},
    {"client_token", BAOREAD_TOKEN, PLACE_AUTH, PLACE_TOKEN},
    {"data", BAOREAD_VALUE, PLACE_ROOT, PLACE_OUTER_DATA},
    {"data", BAOREAD_VALUE, PLACE_OUTER_DATA, PLACE_INNER_DATA},
    {"value", BAOREAD_VALUE, PLACE_INNER_DATA, PLACE_VALUE},
    {"data", BAOREAD_VERSION, PLACE_ROOT, PLACE_ENTRY},
    {"current_version", BAOREAD_VERSION, PLACE_ENTRY, PLACE_CURRENT},
    {"versions", BAOREAD_VERSION, PLACE_ENTRY, PLACE_VERSIONS},
    {"deletion_time", BAOREAD_VERSION, PLACE_ONE_VERSION, PLACE_DELETION},
    {"destroyed", BAOREAD_VERSION, PLACE_ONE_VERSION, PLACE_DESTROYED},
};

static bool number_of(core_str_t text, uint32_t *number) {
    uint32_t sum = 0;
    if (text.len == 0 || text.len > NUMBER_DIGITS) return false;
    for (size_t index = 0; index < text.len; index++) {
        uint32_t digit = (unsigned char)text.ptr[index];
        if (digit < '0' || digit > '9') return false;
        sum = sum * NUMBER_BASE + (digit - '0');
    }
    *number = sum;
    return true;
}

static bool sees_once(baoread *reader, uint8_t mark) {
    if ((reader->seen & mark) != 0) return false;
    reader->seen |= mark;
    return true;
}

static place place_after(const baoread *reader, place from, core_str_t key) {
    for (size_t index = 0; index < sizeof STEPS / sizeof STEPS[0]; index++) {
        const step *one = &STEPS[index];
        if (one->want == reader->want && one->from == from && core_str_eq(key, core_str_from_cstr(one->key))) return one->next;
    }
    return PLACE_NONE;
}

static bool take_key(baoread *reader, const jpull_tok_t *token) {
    place from = reader->at[reader->depth - 1u];
    reader->at[reader->depth] = PLACE_NONE;
    if (token->overlong) return true;
    if (from != PLACE_VERSIONS) {
        reader->at[reader->depth] = place_after(reader, from, token->text) & UINT8_MAX;
        return true;
    }
    memset(&reader->open, 0, sizeof reader->open);
    reader->at[reader->depth] = PLACE_ONE_VERSION;
    return number_of(token->text, &reader->open.number);
}

static bool open_level(baoread *reader, bool is_object) {
    uint8_t *here = &reader->at[reader->depth];
    if (reader->depth >= BAOREAD_DEPTH) return false;
    if (reader->depth == 0) *here = PLACE_ROOT;
    if (!is_object) *here = PLACE_NONE;
    if (*here == PLACE_INNER_DATA) reader->seen |= BAOREAD_SAW_FIELDS;
    reader->depth++;
    reader->at[reader->depth] = PLACE_NONE;
    return true;
}

static bool close_level(baoread *reader) {
    if (reader->depth == 0) return false;
    reader->depth--;
    if (reader->at[reader->depth] == PLACE_ONE_VERSION) {
        if (reader->open.number == reader->newest.number) return false;
        if (reader->open.number > reader->newest.number) reader->newest = reader->open;
    }
    return true;
}

static bool take_text(baoread *reader, const jpull_tok_t *token) {
    if (!sees_once(reader, BAOREAD_SAW_TEXT)) return false;
    if (token->kind == JP_NULL) return true;
    if (token->kind != JP_STRING) {
        reader->found = BAOREAD_OTHER_KIND;
        return true;
    }
    if (token->overlong || token->text.len > BAOREAD_TEXT_MAX || !core_narrow_u32(token->text.len, &reader->text_len)) {
        reader->found = BAOREAD_TOO_LONG;
        return true;
    }
    if (token->text.len == 0) return true;
    memcpy(reader->text, token->text.ptr, token->text.len);
    reader->found = BAOREAD_OK;
    return true;
}

static bool take_flag(baoread *reader, const jpull_tok_t *token, uint8_t mark, bool shut_when) {
    if (token->kind != JP_TRUE && token->kind != JP_FALSE) return false;
    if ((token->kind == JP_TRUE) == shut_when) reader->sealed = true;
    return sees_once(reader, mark);
}

static bool take_current(baoread *reader, const jpull_tok_t *token) {
    if (token->kind != JP_NUMBER || token->overlong || !number_of(token->text, &reader->current)) return false;
    return sees_once(reader, BAOREAD_SAW_CURRENT);
}

static bool take_deletion(baoread *reader, const jpull_tok_t *token) {
    if (token->kind != JP_STRING) return false;
    if (token->overlong || token->text.len > 0) reader->open.gone = true;
    return true;
}

static bool take_destroyed(baoread *reader, const jpull_tok_t *token) {
    if (token->kind != JP_TRUE && token->kind != JP_FALSE) return false;
    if (token->kind == JP_TRUE) reader->open.destroyed = true;
    return true;
}

static bool take_scalar(baoread *reader, const jpull_tok_t *token) {
    switch (reader->at[reader->depth]) {
    case PLACE_SEALED: return take_flag(reader, token, BAOREAD_SAW_SEALED, true);
    case PLACE_INITIALIZED: return take_flag(reader, token, BAOREAD_SAW_INITIALIZED, false);
    case PLACE_TOKEN: return take_text(reader, token);
    case PLACE_VALUE: return take_text(reader, token);
    case PLACE_CURRENT: return take_current(reader, token);
    case PLACE_DELETION: return take_deletion(reader, token);
    case PLACE_DESTROYED: return take_destroyed(reader, token);
    case PLACE_ONE_VERSION: return false;
    default: return true;
    }
}

static bool opens_on_leaf(baoread *reader) {
    switch (reader->at[reader->depth]) {
    case PLACE_TOKEN:
    case PLACE_VALUE:
        reader->found = BAOREAD_OTHER_KIND;
        return sees_once(reader, BAOREAD_SAW_TEXT);
    case PLACE_SEALED:
    case PLACE_INITIALIZED:
    case PLACE_CURRENT:
    case PLACE_DELETION:
    case PLACE_DESTROYED: return false;
    default: return true;
    }
}

bool baoread_token(baoread *reader, const jpull_tok_t *token) {
    switch (token->kind) {
    case JP_BEGIN_OBJ: return opens_on_leaf(reader) && open_level(reader, true);
    case JP_BEGIN_ARR: return opens_on_leaf(reader) && open_level(reader, false);
    case JP_END_OBJ:
    case JP_END_ARR: return close_level(reader);
    case JP_KEY: return take_key(reader, token);
    default: return take_scalar(reader, token);
    }
}
