#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/brief/brief.h"

enum { CARD_OTHER = 0, CARD_TITLE = 1, CARD_BODY = 2, CARD_LABELS = 3 };

enum { CARD_ROOT = 1, CARD_LABEL = 3, CARD_SEEN = 1 };

static const char card_title[] = "title";
static const char card_body[] = "body";
static const char card_labels[] = "labels";
static const char card_name[] = "name";
static const char card_comma[] = ", ";

static bool same_key(core_str_t text, const char *word) {
    return text.len == strlen(word) && memcmp(text.ptr, word, text.len) == 0;
}

static uint32_t field_of(core_str_t text) {
    if (same_key(text, card_title)) return CARD_TITLE;
    if (same_key(text, card_body)) return CARD_BODY;
    return same_key(text, card_labels) ? CARD_LABELS : CARD_OTHER;
}

static void take_key(brief_reader *reader, core_str_t text) {
    if (reader->depth == CARD_ROOT) reader->field = field_of(text);
    if (reader->depth == CARD_LABEL) reader->name = same_key(text, card_name);
}

static bool copy_text(char *into, uint32_t *used, size_t cap, core_str_t text) {
    if (text.len > cap - *used) return false;
    if (text.len > 0u) memcpy(into + *used, text.ptr, text.len);
    *used = (*used + text.len) & UINT32_MAX;
    return true;
}

static bool add_label(brief_card *card, core_str_t text) {
    core_str_t comma = {card_comma, sizeof card_comma - 1u};
    if (card->labels_len > 0u && !copy_text(card->labels, &card->labels_len, BRIEF_LABELS_MAX, comma)) return false;
    return copy_text(card->labels, &card->labels_len, BRIEF_LABELS_MAX, text);
}

static bool label_name(const brief_reader *reader) {
    return reader->depth == CARD_LABEL && reader->field == CARD_LABELS && reader->name;
}

static bool take_root(brief_reader *reader, const jpull_tok_t *token, brief_card *card) {
    if (reader->field != CARD_TITLE && reader->field != CARD_BODY) return true;
    if (token->overlong) return false;
    if (reader->field == CARD_BODY) return copy_text(card->body, &card->body_len, BRIEF_BODY_MAX, token->text);
    reader->seen |= CARD_SEEN;
    return copy_text(card->title, &card->title_len, BRIEF_TITLE_MAX, token->text);
}

static bool take_string(brief_reader *reader, const jpull_tok_t *token, brief_card *card) {
    if (reader->depth == CARD_ROOT) return take_root(reader, token, card);
    if (!label_name(reader)) return true;
    return !token->overlong && add_label(card, token->text);
}

static bool take_token(brief_reader *reader, const jpull_tok_t *token, brief_card *card) {
    if (token->kind == JP_BEGIN_OBJ || token->kind == JP_BEGIN_ARR) reader->depth++;
    if (token->kind == JP_END_OBJ || token->kind == JP_END_ARR) reader->depth--;
    if (token->kind == JP_KEY) take_key(reader, token->text);
    if (token->kind == JP_STRING) return take_string(reader, token, card);
    return token->kind != JP_ERROR && token->kind != JP_NEED_MORE;
}

bool brief_card_read(brief_reader *reader, const unsigned char *bytes, size_t len, brief_card *card) {
    jpull_limits_t limits = {.max_depth = BRIEF_JSON_DEPTH, .max_string = SIZE_MAX, .skip_overlong = true};
    jpull_tok_t token;
    memset(reader, 0, sizeof *reader);
    memset(card, 0, sizeof *card);
    if (bytes == NULL || !jpull_init(&reader->parser, reader->scratch, sizeof reader->scratch, &limits)) return false;
    if (!jpull_feed(&reader->parser, (core_str_t){(const char *)bytes, len}, true)) return false;
    for (size_t count = 0; count <= len + 1u; count++) {
        if (jpull_next(&reader->parser, &token) == JP_END) return reader->seen == CARD_SEEN;
        if (!take_token(reader, &token, card)) return false;
    }
    return false;
}
