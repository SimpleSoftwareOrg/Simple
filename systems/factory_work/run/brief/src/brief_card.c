#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/brief/brief.h"

enum { CARD_OTHER = 0, CARD_TITLE = 1, CARD_BODY = 2, CARD_LABELS = 3, CARD_AUTHOR = 4, CARD_PULL = 5, CARD_DECISIONS = 6,
       CARD_MORE = 7, CARD_CHANGED = 8, CARD_MISSING = 9 };

enum { CARD_ROOT = 1, CARD_LABEL = 3, CARD_SEEN = 1, CARD_UTF8_MASK = 0xC0, CARD_UTF8_TAIL = 0x80 };

static const char card_title[] = "title";
static const char card_body[] = "body";
static const char card_labels[] = "labels";
static const char card_author[] = "author_association";
static const char card_pull[] = "pull_request";
static const char card_decisions[] = "decisions";
static const char card_more[] = "decisions_more";
static const char card_changed[] = "decisions_changed";
static const char card_missing[] = "comments_missing";
static const char card_owner[] = "OWNER";
static const char card_member[] = "MEMBER";
static const char card_collaborator[] = "COLLABORATOR";
static const char card_name[] = "name";
static const char card_comma[] = ", ";

static bool same_key(core_str_t text, const char *word) {
    return text.len == strlen(word) && memcmp(text.ptr, word, text.len) == 0;
}

static uint32_t field_of(core_str_t text) {
    if (same_key(text, card_title)) return CARD_TITLE;
    if (same_key(text, card_body)) return CARD_BODY;
    if (same_key(text, card_labels)) return CARD_LABELS;
    if (same_key(text, card_author)) return CARD_AUTHOR;
    if (same_key(text, card_decisions)) return CARD_DECISIONS;
    if (same_key(text, card_more)) return CARD_MORE;
    if (same_key(text, card_changed)) return CARD_CHANGED;
    if (same_key(text, card_missing)) return CARD_MISSING;
    return same_key(text, card_pull) ? CARD_PULL : CARD_OTHER;
}

static void take_key(brief_reader *reader, core_str_t text) {
    if (reader->depth == CARD_ROOT) reader->field = field_of(text);
    if (reader->depth == CARD_LABEL) reader->name = same_key(text, card_name);
}

static bool copy_text(char *into, uint32_t *used, size_t cap, core_str_t text) {
    if (text.len > cap - *used) return false;
    if (text.len > 0u) memcpy(into + *used, text.ptr, text.len);
    *used = core_at_most_u32(*used + text.len, core_at_most_u32(cap, UINT32_MAX));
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

static bool inside_author(core_str_t text) {
    return same_key(text, card_owner) || same_key(text, card_member) || same_key(text, card_collaborator);
}

static bool take_author(brief_card *card, const jpull_tok_t *token) {
    if (!token->overlong && inside_author(token->text)) {
        if (card->author != BRIEF_AUTHOR_OUTSIDE) card->author = BRIEF_AUTHOR_INSIDE;
        return true;
    }
    card->author = BRIEF_AUTHOR_OUTSIDE;
    return true;
}

static bool take_decisions(brief_card *card, const jpull_tok_t *token) {
    size_t kept = token->text.len > BRIEF_DECISIONS_MAX ? BRIEF_DECISIONS_MAX : token->text.len;
    if (token->overlong) return false;
    while (kept > 0u && kept < token->text.len && ((unsigned char)token->text.ptr[kept] & CARD_UTF8_MASK) == CARD_UTF8_TAIL) kept--;
    if (kept < token->text.len) card->decisions_more = 1u;
    card->decisions_len = 0;
    return copy_text(card->decisions, &card->decisions_len, BRIEF_DECISIONS_MAX, (core_str_t){token->text.ptr, kept});
}

static bool take_root(brief_reader *reader, const jpull_tok_t *token, brief_card *card) {
    if (reader->field == CARD_AUTHOR) return take_author(card, token);
    if (reader->field == CARD_DECISIONS) return take_decisions(card, token);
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

static void take_sort(brief_reader *reader, const jpull_tok_t *token, brief_card *card) {
    if (token->kind == JP_KEY || token->kind == JP_END_OBJ || token->kind == JP_END_ARR) return;
    if (token->kind == JP_FALSE) {
        if (card->sort != BRIEF_SORT_PULL) card->sort = BRIEF_SORT_ISSUE;
    } else {
        card->sort = BRIEF_SORT_PULL;
    }
    reader->field = CARD_OTHER;
}

static void take_marks(uint32_t field, brief_card *card) {
    if (field == CARD_MORE) card->decisions_more = 1u;
    if (field == CARD_CHANGED) card->decisions_changed = 1u;
    if (field == CARD_MISSING) card->comments_missing = 1u;
}

static bool card_token_ok(const jpull_tok_t *token) {
    return token->kind != JP_ERROR && token->kind != JP_NEED_MORE;
}

static uint32_t card_step_depth(brief_reader *reader, const jpull_tok_t *token) {
    uint32_t before = reader->depth;
    if (token->kind == JP_BEGIN_OBJ || token->kind == JP_BEGIN_ARR) reader->depth++;
    if (token->kind == JP_END_OBJ || token->kind == JP_END_ARR) reader->depth--;
    return before;
}

static bool take_token(brief_reader *reader, const jpull_tok_t *token, brief_card *card) {
    uint32_t before = card_step_depth(reader, token);
    if (token->kind == JP_KEY) take_key(reader, token->text);
    if (before == CARD_ROOT && reader->field == CARD_PULL) {
        take_sort(reader, token, card);
        return card_token_ok(token);
    }
    if (before == CARD_ROOT && token->kind == JP_TRUE) take_marks(reader->field, card);
    if (token->kind == JP_STRING) return take_string(reader, token, card);
    return card_token_ok(token);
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
