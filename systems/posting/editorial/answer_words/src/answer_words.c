#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_words/posting_words.h"

enum { ANSWER_WORDS_HASH_SIGNS = 64 };

static uint32_t parse_decimal_u32(const unsigned char *bytes, size_t len) {
    uint64_t value = 0u;
    uint32_t out = 0u;
    for (size_t idx = 0u; idx < len; idx++) {
        if (bytes[idx] < '0' || bytes[idx] > '9') return 0u;
        value = value * CORE_DECIMAL_BASE + (uint64_t)(bytes[idx] - '0');
        if (value > UINT32_MAX) return 0u;
    }
    memcpy(&out, &value, sizeof out);
    return out;
}

static uint8_t parse_decimal_u8(const unsigned char *bytes, size_t len) {
    uint32_t value = parse_decimal_u32(bytes, len);
    uint8_t out = 0;
    return core_narrow_u8(value, &out) ? out : 0u;
}

static size_t find_space(const unsigned char *bytes, size_t len) {
    for (size_t idx = 0u; idx < len; idx++) {
        if (bytes[idx] == ' ') return idx;
    }
    return len;
}

void answer_words_desk(posting_view_buf *buf, uint32_t count, core_str_t field) {
    posting_view_buf_cstr(buf, "desk cannot type this post (");
    posting_view_buf_u64(buf, count);
    posting_view_buf_cstr(buf, count == 1u ? " character, first field " : " characters, first field ");
    posting_view_buf_plain(buf, field.ptr, field.len);
    posting_view_buf_cstr(buf, ").\n");
}

static void format_period_desk_refusal(posting_view_buf *buf, const unsigned char *rest, size_t len) {
    size_t split = find_space(rest, len);
    uint32_t count = parse_decimal_u32(rest, split);
    if (count == 0u || split + 1u >= len) {
        posting_view_buf_cstr(buf, posting_view_reason_text(POSTING_REASON_DESK_UNTYPEABLE));
        posting_view_buf_raw(buf, "\n", 1u);
        return;
    }
    answer_words_desk(buf, count, (core_str_t){(const char *)(rest + split + 1u), len - split - 1u});
}

static void format_period_pictures(posting_view_buf *buf, const unsigned char *rest, size_t len) {
    size_t split = find_space(rest, len);
    uint32_t have = parse_decimal_u32(rest, split);
    uint32_t least = split + 1u < len ? parse_decimal_u32(rest + split + 1u, len - split - 1u) : 0u;
    posting_view_buf_cstr(buf, "the post has ");
    posting_view_buf_u64(buf, have);
    posting_view_buf_cstr(buf, have == 1u ? " picture, but its channel needs at least " : " pictures, but its channel needs at least ");
    posting_view_buf_u64(buf, least);
    posting_view_buf_cstr(buf, ".\n");
}

void answer_words_too_long(posting_view_buf *buf, uint32_t count, uint32_t most) {
    posting_view_buf_cstr(buf, goes_out_words(GOES_OUT_TOO_LONG));
    if (count > most) {
        posting_view_buf_cstr(buf, " (");
        posting_view_buf_u64(buf, count - most);
        posting_view_buf_cstr(buf, " too many: ");
        posting_view_buf_u64(buf, count);
        posting_view_buf_cstr(buf, " characters, the channel takes ");
        posting_view_buf_u64(buf, most);
        posting_view_buf_cstr(buf, ")");
    }
    posting_view_buf_cstr(buf, ". Call edit with a shorter text.");
}

static void format_period_too_long(posting_view_buf *buf, const unsigned char *rest, size_t len) {
    const size_t split = find_space(rest, len);
    const uint32_t most = split + 1u < len ? parse_decimal_u32(rest + split + 1u, len - split - 1u) : 0u;
    answer_words_too_long(buf, parse_decimal_u32(rest, split), most);
    posting_view_buf_raw(buf, "\n", 1u);
}

uint32_t answer_words_approved(ev_bytes tail, uint8_t *post_ids) {
    uint32_t approved = 0u;
    size_t start = 0;
    for (size_t idx = 0; tail.bytes != NULL && idx < tail.len && approved < POSTING_APPROVE_PERIOD_MAX; idx++) {
        const char *line = (const char *)tail.bytes + start;
        if (tail.bytes[idx] != '\n') continue;
        if (idx - start >= POSTING_LINES_PERIOD_APPROVED_BYTES && line[POSTING_LINES_PERIOD_VERDICT_AT] == '1' &&
            posting_fields_parse_hex((core_str_t){line, POSTING_LINES_PERIOD_ID_SIGNS}, post_ids + (size_t)approved * EDITORIAL_ID_BYTES, EDITORIAL_ID_BYTES)) {
            approved += 1u;
        }
        start = idx + 1u;
    }
    return approved;
}

void answer_words_reason(posting_view_buf *buf, uint8_t reason) {
    if (posting_view_reason_known(reason)) {
        posting_view_buf_cstr(buf, posting_view_reason_text(reason));
        return;
    }
    posting_view_buf_cstr(buf, "Refused: unknown reason ");
    posting_view_buf_u64(buf, reason);
    posting_view_buf_cstr(buf, ".");
}

static void put_other_refusal(posting_view_buf *buf, uint8_t reason) {
    if (reason == POSTING_REASON_BAD_TRANSITION) {
        posting_view_buf_cstr(buf, "it is not a draft any more: it was approved, withdrawn or rejected, or it is stale; call show to see which");
    } else if (reason == POSTING_REASON_OK) {
        posting_view_buf_cstr(buf, "Refused: unknown reason.");
    } else {
        answer_words_reason(buf, reason);
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

static bool put_period_numbers(posting_view_buf *buf, uint8_t reason, const unsigned char *rest, size_t len) {
    if (reason == POSTING_REASON_DESK_UNTYPEABLE) format_period_desk_refusal(buf, rest, len);
    else if (reason == POSTING_REASON_TOO_FEW_PICTURES) format_period_pictures(buf, rest, len);
    else if (reason == POSTING_REASON_TOO_LONG) format_period_too_long(buf, rest, len);
    else return false;
    return true;
}

static void put_period_refusal(posting_view_buf *buf, uint8_t reason, const unsigned char *rest, size_t len) {
    if (len > 0u && put_period_numbers(buf, reason, rest, len)) return;
    if ((reason == POSTING_REASON_RESTRICTED_TERM || reason == POSTING_REASON_FORBIDDEN_PRICE) && len > 0u) {
        if (buf->cap > 0u && !buf->overflow) {
            buf->cap -= 1u;
            answer_words_put_quoted(buf, reason, (core_str_t){(const char *)rest, len});
            buf->cap += 1u;
        }
        posting_view_buf_raw(buf, "\n", 1u);
        return;
    }
    put_other_refusal(buf, reason);
}

void answer_words_period_line(posting_view_buf *buf, const unsigned char *line, size_t len) {
    size_t rest;
    uint8_t reason;
    if (len < POSTING_LINES_PERIOD_REASON_AT || line[POSTING_LINES_PERIOD_ID_SIGNS] != ' ' || line[POSTING_LINES_PERIOD_VERDICT_END] != ' ') return;
    posting_view_buf_plain(buf, (const char *)line, POSTING_LINES_PERIOD_ID_SIGNS);
    if (line[POSTING_LINES_PERIOD_VERDICT_AT] == '1') {
        posting_view_buf_cstr(buf, len > POSTING_LINES_PERIOD_APPROVED_BYTES ? " approved, at another time than on its sheet" : " approved");
        return;
    }
    rest = POSTING_LINES_PERIOD_REASON_AT + find_space(line + POSTING_LINES_PERIOD_REASON_AT, len - POSTING_LINES_PERIOD_REASON_AT);
    reason = parse_decimal_u8(line + POSTING_LINES_PERIOD_REASON_AT, rest - POSTING_LINES_PERIOD_REASON_AT);
    posting_view_buf_cstr(buf, " refused: ");
    put_period_refusal(buf, reason, line + rest + 1u, rest + 1u < len ? len - rest - 1u : 0u);
}

void answer_words_period_head(posting_view_buf *buf, const editorial_posting_answered *answer) {
    posting_view_buf_cstr(buf, "approve_period: approved=");
    posting_view_buf_u64(buf, answer->count);
    posting_view_buf_cstr(buf, " refused=");
    posting_view_buf_u64(buf, answer->refused_count);
    posting_view_buf_cstr(buf, " unlisted_in_period=");
    posting_view_buf_u64(buf, answer->revision);
    posting_view_buf_raw(buf, "\n", 1u);
}

static const char *answer_words_edited_next_line(uint8_t approve_verdict) {
    if (approve_verdict == ANSWER_WORDS_APPROVE_BEING_SENT) {
        return "\nNothing of this new text goes out before it is approved. The post is being sent right now with its"
               " older text, and the channel has not answered yet. Wait a minute, then call waiting: it names the next step.\n";
    }
    if (approve_verdict == ANSWER_WORDS_APPROVE_TAKES) {
        return "\nNothing goes out before it is approved: call show, then approve.\n";
    }
    if (approve_verdict == ANSWER_WORDS_APPROVE_REFUSES) {
        return "\nNothing goes out before it is approved: look at it with show; `approve` refuses this post now, and show says why.\n";
    }
    return "\nNothing goes out before it is approved: look at it with show.\n";
}

void answer_words_edited(posting_view_buf *buf, const editorial_posting_answered *answer, ev_bytes tail,
                         uint8_t approve_verdict) {
    posting_view_buf_cstr(buf, "Edited post ");
    posting_view_buf_hex(buf, answer->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " revision=");
    posting_view_buf_u64(buf, answer->revision);
    if (answer->has_blob != 0u && tail.len >= ANSWER_WORDS_HASH_SIGNS && tail.bytes != NULL) {
        posting_view_buf_cstr(buf, " text_blob=");
        posting_view_buf_plain(buf, (const char *)tail.bytes, ANSWER_WORDS_HASH_SIGNS);
        posting_view_buf_cstr(buf, " bytes=");
        posting_view_buf_u64(buf, answer->count);
    }
    posting_view_buf_cstr(buf, answer_words_edited_next_line(approve_verdict));
}

void answer_words_changed_text(posting_view_buf *buf, const editorial_posting_answered *answer, ev_bytes tail) {
    const uint32_t skip = answer->has_blob != 0u ? ANSWER_WORDS_HASH_SIGNS : 0u;
    if (tail.bytes == NULL || tail.len <= skip) return;
    posting_view_buf_raw(buf, (const char *)tail.bytes + skip, tail.len - skip);
}

void answer_words_scheduled(posting_view_buf *buf, const editorial_posting_answered *answer) {
    posting_view_buf_cstr(buf, "Scheduled post ");
    posting_view_buf_hex(buf, answer->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " revision=");
    posting_view_buf_u64(buf, answer->revision);
    posting_view_buf_cstr(buf, " ch=");
    posting_view_buf_u64(buf, answer->count);
    posting_view_buf_cstr(buf, " due_utc=");
    posting_view_buf_i64(buf, answer->period_from_utc);
    posting_view_buf_raw(buf, "\n", 1u);
}

void answer_words_cleared(posting_view_buf *buf, const editorial_posting_answered *answer) {
    posting_view_buf_cstr(buf, "Cleared stop site_id=");
    posting_view_buf_u64(buf, answer->revision);
    posting_view_buf_cstr(buf, " reason=");
    posting_view_buf_u64(buf, answer->count);
    posting_view_buf_raw(buf, "\n", 1u);
}

void answer_words_decided(posting_view_buf *buf, const editorial_posting_answered *answer) {
    bool approved = answer->action == POSTING_TOOL_APPROVE;
    posting_view_buf_cstr(buf, approved ? "Approved post "
                               : (answer->action == POSTING_TOOL_REJECT ? "Rejected post " : "Withdrawn post "));
    posting_view_buf_hex(buf, answer->post_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, " revision=");
    posting_view_buf_u64(buf, answer->revision);
}
