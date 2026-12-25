#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/posting/editorial/posting_page/src/posting_page_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    POSTING_PAGE_SAID_KEY_SLOTS = 48,
    POSTING_PAGE_SAID_SLOT_CANNOT = 36,
    POSTING_PAGE_SAID_SLOT_PRICE = 44,
    POSTING_PAGE_SAID_SLOT_OTHER = 46,
    POSTING_PAGE_SAID_SLOT_NO_EVENT = 47
};

typedef enum posting_page_said_kind {
    POSTING_PAGE_SAID_NOTE = 0,
    POSTING_PAGE_SAID_PART = 1,
    POSTING_PAGE_SAID_FACT = 2,
    POSTING_PAGE_SAID_EMPTY = 3
} posting_page_said_kind;

typedef struct posting_page_said_rule {
    const char *prefix;
    const char *key;
    uint8_t kind;
    uint8_t target;
    uint8_t key_slot;
    uint8_t reserved[5];
} posting_page_said_rule;

typedef struct posting_page_said_state {
    uint8_t key_counts[POSTING_PAGE_SAID_KEY_SLOTS];
} posting_page_said_state;

static const posting_page_said_rule POSTING_PAGE_SAID_RULES[] = {
    {.prefix = "cut: none", .key = "cut", .kind = POSTING_PAGE_SAID_EMPTY, .target = 0u, .key_slot = 0u},
    {.prefix = "publications: none", .key = "publications", .kind = POSTING_PAGE_SAID_EMPTY, .target = 0u, .key_slot = 1u},
    {.prefix = "publications:", .key = "publications", .kind = POSTING_PAGE_SAID_EMPTY, .target = 0u, .key_slot = 1u},
    {.prefix = "state: ", .key = "state", .kind = POSTING_PAGE_SAID_PART, .target = POSTING_PART_STATE, .key_slot = 2u},
    {.prefix = "needs: ", .key = "needs", .kind = POSTING_PAGE_SAID_PART, .target = POSTING_PART_REASON, .key_slot = 3u},
    {.prefix = "do: ", .key = "do", .kind = POSTING_PAGE_SAID_PART, .target = POSTING_PART_DO, .key_slot = 4u},
    {.prefix = "proposed: ", .key = "proposed", .kind = POSTING_PAGE_SAID_PART, .target = POSTING_PART_PROPOSED, .key_slot = 5u},
    {.prefix = "after approve: ", .key = "after_approve", .kind = POSTING_PAGE_SAID_PART, .target = POSTING_PART_AFTER, .key_slot = 6u},
    {.prefix = "content_hash: ", .key = "content_hash", .kind = POSTING_PAGE_SAID_PART, .target = POSTING_PART_HASH, .key_slot = 7u},
    {.prefix = "button: ", .key = "button", .kind = POSTING_PAGE_SAID_PART, .target = POSTING_PART_BUTTON, .key_slot = 8u},
    {.prefix = "place: ", .key = "place", .kind = POSTING_PAGE_SAID_PART, .target = POSTING_PART_PLACE, .key_slot = 9u},
    {.prefix = "written: ", .key = "written", .kind = POSTING_PAGE_SAID_PART, .target = POSTING_PART_WRITTEN, .key_slot = 10u},
    {.prefix = "post: ", .key = "post", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_POST, .key_slot = 11u},
    {.prefix = "event: ", .key = "event", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_EVENT, .key_slot = 12u},
    {.prefix = "channel: ", .key = "channel", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_CHANNEL, .key_slot = 13u},
    {.prefix = "lang: ", .key = "lang", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_LANG, .key_slot = 14u},
    {.prefix = "revision: ", .key = "revision", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_REVISION, .key_slot = 15u},
    {.prefix = "title: ", .key = "title", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_TITLE, .key_slot = 16u},
    {.prefix = "date: ", .key = "date", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_DATE, .key_slot = 17u},
    {.prefix = "starts: ", .key = "starts", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_STARTS, .key_slot = 18u},
    {.prefix = "ends: ", .key = "ends", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_ENDS, .key_slot = 19u},
    {.prefix = "channel_name: ", .key = "channel_name", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_CHANNEL_NAME, .key_slot = 20u},
    {.prefix = "text_blob: ", .key = "text_blob", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_TEXT_BLOB, .key_slot = 21u},
    {.prefix = "images: ", .key = "images", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_IMAGES, .key_slot = 22u},
    {.prefix = "image: ", .key = "image", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_IMAGE, .key_slot = 23u},
    {.prefix = "pub ", .key = "pub", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_PUB, .key_slot = 24u},
    {.prefix = "more_publications=", .key = "more_publications", .kind = POSTING_PAGE_SAID_FACT, .target = POSTING_PAGE_FACT_MORE_PUBS, .key_slot = 25u},
    {.prefix = "plan lost", .key = "plan_lost", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 26u},
    {.prefix = "not sent", .key = "not_sent", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 27u},
    {.prefix = "refused: ", .key = "refused", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 28u},
    {.prefix = "week: ", .key = "week", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 29u},
    {.prefix = "unseen: ", .key = "unseen", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 30u},
    {.prefix = "hidden: ", .key = "hidden", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 31u},
    {.prefix = "online: ", .key = "online", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 32u},
    {.prefix = "no room: ", .key = "no_room", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 33u},
    {.prefix = "not settled: ", .key = "not_settled", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 34u},
    {.prefix = "wait: ", .key = "wait", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 35u},
    {.prefix = "cannot go out: ", .key = "cannot_go_out", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 36u},
    {.prefix = "This post has no text, as the form of its route says:", .key = "no_text", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 37u},
    {.prefix = "picture: ", .key = "picture", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 38u},
    {.prefix = "cut: ", .key = "cut", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 0u},
    {.prefix = "kept: ", .key = "kept", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 39u},
    {.prefix = "choose: ", .key = "choose", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 40u},
    {.prefix = "check: ", .key = "check", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 41u},
    {.prefix = "edited_text_new_time", .key = "edited_text_new_time", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 42u},
    {.prefix = "new_text", .key = "new_text", .kind = POSTING_PAGE_SAID_NOTE, .target = 0u, .key_slot = 43u},
};

static const posting_page_said_rule POSTING_PAGE_SAID_OTHER = {
    .prefix = "", .key = "other", .kind = POSTING_PAGE_SAID_NOTE, .key_slot = POSTING_PAGE_SAID_SLOT_OTHER};

static bool posting_page_said_eq_cstr(core_str_t text, const char *word) {
    size_t need = strlen(word);
    return text.len == need && memcmp(text.ptr, word, need) == 0;
}

bool posting_page_said_starts(core_str_t text, const char *prefix) {
    size_t need = strlen(prefix);
    return text.len >= need && memcmp(text.ptr, prefix, need) == 0;
}

static bool posting_page_said_is_stop(core_str_t line) {
    return posting_page_said_eq_cstr(line, "text:") || posting_page_said_eq_cstr(line, "text: none");
}

static bool posting_page_said_is_cont(core_str_t line) {
    return line.len >= 2u && line.ptr[0] == '|' && line.ptr[1] == ' ';
}

static const posting_page_said_rule *posting_page_said_find_rule(core_str_t sentence) {
    size_t total = sizeof POSTING_PAGE_SAID_RULES / sizeof POSTING_PAGE_SAID_RULES[0];
    for (size_t index = 0u; index < total; index++) {
        const posting_page_said_rule *rule = &POSTING_PAGE_SAID_RULES[index];
        if (rule->kind == POSTING_PAGE_SAID_EMPTY) {
            if (posting_page_said_eq_cstr(sentence, rule->prefix)) {
                return rule;
            }
        } else if (posting_page_said_starts(sentence, rule->prefix)) {
            return rule;
        }
    }
    return &POSTING_PAGE_SAID_OTHER;
}

static core_str_t posting_page_said_format_id(const char *base, uint8_t count, char *dst, size_t cap) {
    core_buf_t buf;
    if (!core_buf_init(&buf, dst, cap)) {
        return (core_str_t){NULL, 0u};
    }
    core_buf_put_str(&buf, core_str_from_cstr(base));
    if (count > 1u) {
        core_buf_put_char(&buf, '_');
        core_buf_put_u64(&buf, (uint64_t)count);
    }
    return buf.overflow ? (core_str_t){NULL, 0u} : core_buf_str(&buf);
}

static void posting_page_said_emit_note(posting_page_said_state *state, posting_page_said_out *out,
                                        const posting_page_said_rule *rule, core_str_t sentence) {
    char *id_dst;
    core_str_t note_id;
    uint32_t slot = out->note_count;
    if (out->notes == NULL || out->note_ids == NULL || slot >= out->note_cap || out->note_id_cap == 0u ||
        state->key_counts[rule->key_slot] == UINT8_MAX) {
        out->overflow = 1u;
        return;
    }
    state->key_counts[rule->key_slot] += 1u;
    id_dst = out->note_ids + (size_t)slot * out->note_id_cap;
    note_id = posting_page_said_format_id(rule->key, state->key_counts[rule->key_slot], id_dst, out->note_id_cap);
    if (note_id.len == 0u) {
        out->overflow = 1u;
        return;
    }
    out->notes[slot] = (posting_columns_note){.note_id = note_id, .text = sentence};
    out->note_count += 1u;
}

static void posting_page_said_handle(const posting_page_said_context *ctx, posting_page_said_state *state,
                                     posting_page_said_out *out, core_str_t sentence) {
    const posting_page_said_rule *rule = posting_page_said_find_rule(sentence);
    size_t prefix_len = strlen(rule->prefix);
    core_str_t body = {sentence.ptr + prefix_len, sentence.len - prefix_len};
    if (rule->kind == POSTING_PAGE_SAID_EMPTY) {
        return;
    }
    if (rule->kind == POSTING_PAGE_SAID_PART && posting_page_said_check_part(ctx->show, rule->target, body)) {
        return;
    }
    if (rule->kind == POSTING_PAGE_SAID_FACT && posting_page_said_check_fact(ctx, rule->target, sentence, body)) {
        return;
    }
    if (rule->key_slot == POSTING_PAGE_SAID_SLOT_CANNOT && body.len > 0u &&
        ctx->show->item.needs.len == body.len &&
        memcmp(ctx->show->item.needs.ptr, body.ptr, body.len) == 0) {
        return;
    }
    posting_page_said_emit_note(state, out, rule, sentence);
}

static size_t posting_page_said_line_end(const posting_view_buf *sheet, size_t start) {
    size_t pos = start;
    while (pos < sheet->used && sheet->data[pos] != '\n') {
        pos += 1u;
    }
    return pos;
}

static size_t posting_page_said_read_sentence(const posting_view_buf *sheet, size_t start, size_t *end_out) {
    size_t end = posting_page_said_line_end(sheet, start);
    size_t next = end < sheet->used ? end + 1u : end;
    while (next < sheet->used) {
        size_t cont_end = posting_page_said_line_end(sheet, next);
        core_str_t cont_line = {sheet->data + next, cont_end - next};
        if (!posting_page_said_is_cont(cont_line)) {
            break;
        }
        end = cont_end;
        next = end < sheet->used ? end + 1u : end;
    }
    *end_out = end;
    return next;
}

static bool posting_page_match_token(core_str_t text, size_t pos, const char *word) {
    static const unsigned char lower[] = "abcdefghijklmnopqrstuvwxyz";
    size_t need = strlen(word);
    if (text.len - pos < need) return false;
    for (size_t idx = 0u; idx < need; idx++) {
        unsigned char lhs = (unsigned char)text.ptr[pos + idx];
        if (lhs >= 'A' && lhs <= 'Z') lhs = lower[lhs - 'A'];
        if (lhs != (unsigned char)word[idx]) return false;
    }
    return true;
}

static size_t posting_page_currency_len(core_str_t text, size_t pos) {
    static const char *const tokens[] = {"\xe2\x82\xac", "\xd0\xbb\xd0\xb2", "euro", "eur", "bgn"};
    for (size_t idx = 0u; idx < sizeof tokens / sizeof tokens[0]; idx++) {
        if (posting_page_match_token(text, pos, tokens[idx])) return strlen(tokens[idx]);
    }
    return 0u;
}

static bool posting_page_mark_token(size_t cur_len, size_t *pos, uint8_t gaps[2]) {
    if (gaps[0] <= 1u) return true;
    gaps[1] = 0u;
    gaps[0] = 2u;
    *pos += cur_len;
    return false;
}

static bool posting_page_step_amount(core_str_t text, size_t *pos, uint8_t gaps[2]) {
    unsigned char byte = (unsigned char)text.ptr[*pos];
    size_t cur_len;
    if (byte >= '0' && byte <= '9') {
        if (gaps[1] <= 1u) return true;
        gaps[0] = 0u;
        gaps[1] = 2u;
        *pos += 1u;
        return false;
    }
    cur_len = posting_page_currency_len(text, *pos);
    if (cur_len > 0u) return posting_page_mark_token(cur_len, pos, gaps);
    gaps[0] = byte == ' ' && gaps[0] == 0u ? 1u : 2u;
    gaps[1] = byte == ' ' && gaps[1] == 0u ? 1u : 2u;
    *pos += 1u;
    return false;
}

static bool posting_page_text_names_amount(core_str_t text) {
    uint8_t gaps[2] = {2u, 2u};
    size_t pos = 0u;
    if (text.ptr == NULL) return false;
    while (pos < text.len) {
        if (posting_page_step_amount(text, &pos, gaps)) return true;
    }
    return false;
}

static bool posting_page_said_next(const posting_view_buf *sheet, size_t *offset, core_str_t *out) {
    while (*offset < sheet->used) {
        size_t end = posting_page_said_line_end(sheet, *offset);
        core_str_t line = {sheet->data + *offset, end - *offset};
        size_t next;
        if (posting_page_said_is_stop(line)) return false;
        if (line.len == 0u) {
            *offset = end < sheet->used ? end + 1u : end;
            continue;
        }
        next = posting_page_said_read_sentence(sheet, *offset, &end);
        *out = (core_str_t){sheet->data + *offset, end - *offset};
        *offset = next;
        return true;
    }
    return false;
}

core_str_t posting_page_find_cannot(const posting_view_buf *sheet) {
    size_t offset = 0u;
    core_str_t line;
    if (sheet == NULL || sheet->data == NULL) return (core_str_t){NULL, 0u};
    while (posting_page_said_next(sheet, &offset, &line)) {
        if (posting_page_said_starts(line, "cannot go out: ")) {
            return (core_str_t){line.ptr + 15u, line.len - 15u};
        }
    }
    return (core_str_t){NULL, 0u};
}

static void posting_page_said_add_extras(const posting_page_said_context *ctx, posting_page_said_state *state,
                                         posting_page_said_out *out) {
    static const posting_page_said_rule price_rule = {
        .prefix = "", .key = "price", .kind = POSTING_PAGE_SAID_NOTE, .key_slot = POSTING_PAGE_SAID_SLOT_PRICE};
    static const posting_page_said_rule no_event_rule = {
        .prefix = "", .key = "no_event", .kind = POSTING_PAGE_SAID_NOTE, .key_slot = POSTING_PAGE_SAID_SLOT_NO_EVENT};
    if (ctx->show->prices.len == 0u && (ctx->show->unread & POSTING_COLUMNS_UNREAD_PRICES) == 0u &&
        posting_page_text_names_amount(ctx->show->text)) {
        posting_page_said_emit_note(state, out, &price_rule,
                                    core_str_from_cstr("price: the text names an amount, the calendar has no prices"));
    }
    if (posting_approval_has_no_event(ctx->event_id)) {
        posting_page_said_emit_note(state, out, &no_event_rule,
                                    core_str_from_cstr("no event: this post was made without one"));
    }
}

void posting_page_said_walk(const posting_view_buf *sheet, const posting_page_said_context *ctx,
                            posting_page_said_out *out) {
    posting_page_said_state state = {0};
    size_t offset = 0u;
    core_str_t sentence;
    if (out == NULL) return;
    out->note_count = 0u;
    out->overflow = 0u;
    if (sheet == NULL || sheet->data == NULL || ctx == NULL || ctx->show == NULL) {
        out->overflow = 1u;
        return;
    }
    while (posting_page_said_next(sheet, &offset, &sentence)) {
        posting_page_said_handle(ctx, &state, out, sentence);
    }
    posting_page_said_add_extras(ctx, &state, out);
}
