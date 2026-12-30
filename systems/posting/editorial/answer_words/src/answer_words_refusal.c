#include <string.h>

#include "lib/base/core/parse.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

enum { ANSWER_WORDS_QUOTE_BUF = 256 };

static void answer_words_sanitize(char *text, size_t len) {
    for (size_t idx = 0u; idx < len; idx++) {
        unsigned char byte = (unsigned char)text[idx];
        if (core_ascii_control(byte)) {
            text[idx] = ' ';
        }
    }
}

static void answer_words_emit_escaped(posting_view_buf *buf, core_str_t quote) {
    for (size_t idx = 0u; idx < quote.len; idx++) {
        unsigned char byte = (unsigned char)quote.ptr[idx];
        if (byte == '"') {
            posting_view_buf_cstr(buf, "\\\"");
        } else {
            char shown = quote.ptr[idx];
            if (core_ascii_control(byte)) shown = ' ';
            posting_view_buf_raw(buf, &shown, 1u);
        }
    }
}

size_t answer_words_quote(const answer_words_refusal *refusal, char *out, size_t out_cap) {
    text_rules_span span;
    text_rules_place place;
    size_t len = 0u;
    if (refusal == NULL || out == NULL || out_cap == 0u) {
        return 0u;
    }
    out[0] = '\0';
    if (refusal->reason != POSTING_REASON_RESTRICTED_TERM && refusal->reason != POSTING_REASON_FORBIDDEN_PRICE) {
        return 0u;
    }
    if (refusal->text.ptr == NULL || refusal->match_len == 0u || refusal->mismatch != 0u) {
        return 0u;
    }
    span = (text_rules_span){.bytes = (const uint8_t *)refusal->text.ptr, .length = refusal->text.len};
    place = (text_rules_place){.offset = refusal->match_offset, .length = refusal->match_len};
    len = text_rules_quote(span, place, out, out_cap);
    answer_words_sanitize(out, len);
    return len;
}

static const char *answer_words_refusal_tail(uint8_t reason) {
    if (reason == POSTING_REASON_RESTRICTED_TERM) {
        return "\", a word from the club's list. Change it, or remove the word with posting_rule_set with kind term_remove.";
    }
    return "\", and this channel takes no prices. Change it.";
}

void answer_words_put_quoted(posting_view_buf *buf, uint8_t reason, core_str_t quote) {
    size_t mark = 0u;
    if (buf == NULL || buf->overflow) {
        return;
    }
    if ((reason != POSTING_REASON_RESTRICTED_TERM && reason != POSTING_REASON_FORBIDDEN_PRICE) ||
        quote.ptr == NULL || quote.len == 0u) {
        posting_view_buf_cstr(buf, posting_view_reason_text(reason));
        return;
    }
    mark = buf->used;
    posting_view_buf_cstr(buf, "Refused: the text contains \"");
    answer_words_emit_escaped(buf, quote);
    posting_view_buf_cstr(buf, answer_words_refusal_tail(reason));
    if (buf->overflow) {
        buf->used = mark;
        buf->overflow = false;
        posting_view_buf_cstr(buf, posting_view_reason_text(reason));
    }
}

void answer_words_text_refusal(posting_view_buf *buf, const answer_words_refusal *refusal) {
    char quoted[ANSWER_WORDS_QUOTE_BUF];
    size_t len = answer_words_quote(refusal, quoted, sizeof quoted);
    if (buf == NULL || refusal == NULL) {
        return;
    }
    answer_words_put_quoted(buf, refusal->reason, (core_str_t){quoted, len});
}
