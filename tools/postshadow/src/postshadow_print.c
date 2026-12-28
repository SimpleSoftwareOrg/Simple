#include <string.h>

#include "tools/postshadow/src/postshadow_internal.h"

enum { PRINT_DEC_BUF = 24, PRINT_LINE_CAP = 2048 };

typedef struct print_writer {
    char *buf;
    size_t cap;
    size_t len;
    bool overflow;
} print_writer;

static void writer_put_bytes(print_writer *writer, const char *bytes, size_t count) {
    if (writer->overflow || count == 0) return;
    if (count > writer->cap - writer->len) {
        writer->overflow = true;
        return;
    }
    memcpy(writer->buf + writer->len, bytes, count);
    writer->len += count;
}

static void writer_put_cstr(print_writer *writer, const char *text) {
    writer_put_bytes(writer, text, strlen(text));
}

static void writer_put_char(print_writer *writer, char byte) {
    writer_put_bytes(writer, &byte, 1);
}

static void writer_put_u64(print_writer *writer, uint64_t value) {
    char rev[PRINT_DEC_BUF];
    char fwd[PRINT_DEC_BUF];
    size_t count = 0;
    do {
        rev[count] = (char)('0' + (value % 10u));
        count += 1;
        value /= 10u;
    } while (value != 0 && count < PRINT_DEC_BUF);
    for (size_t index = 0; index < count; index++) fwd[index] = rev[count - 1u - index];
    writer_put_bytes(writer, fwd, count);
}

static void writer_pad_col(print_writer *writer, const char *text, size_t width) {
    size_t length = strlen(text);
    writer_put_bytes(writer, text, length);
    if (length >= width) {
        writer_put_char(writer, ' ');
        return;
    }
    while (length < width) {
        writer_put_char(writer, ' ');
        length += 1;
    }
}

static void writer_put_u64_col(print_writer *writer, uint64_t value, size_t width) {
    char rev[PRINT_DEC_BUF];
    size_t count = 0;
    do {
        rev[count] = (char)('0' + (value % 10u));
        count += 1;
        value /= 10u;
    } while (value != 0 && count < PRINT_DEC_BUF);
    while (count < width) {
        writer_put_char(writer, ' ');
        width -= 1;
    }
    for (size_t index = 0; index < count; index++) writer_put_char(writer, rev[count - 1u - index]);
}

bool postshadow_emit_cstr(postshadow_sink sink, const char *text) {
    if (sink.write_line == NULL) return true;
    return sink.write_line(sink.context, core_str_from_cstr(text));
}

bool postshadow_emit_err_line(postshadow_sink sink, uint64_t line_number, const char *message) {
    char buf[256];
    print_writer writer = {buf, sizeof buf, 0, false};
    if (sink.write_line == NULL) return true;
    writer_put_cstr(&writer, "line ");
    writer_put_u64(&writer, line_number);
    writer_put_cstr(&writer, ": ");
    writer_put_cstr(&writer, message);
    if (writer.overflow) return false;
    return sink.write_line(sink.context, (core_str_t){buf, writer.len});
}

static void put_escaped_byte(print_writer *writer, unsigned char byte) {
    static const char hex[] = "0123456789abcdef";
    if (byte == (unsigned char)'\\') {
        writer_put_cstr(writer, "\\\\");
    } else if (byte == (unsigned char)'\t') {
        writer_put_cstr(writer, "\\t");
    } else if (byte == (unsigned char)'\r') {
        writer_put_cstr(writer, "\\r");
    } else if (byte < 0x20u || byte == 0x7fu) {
        writer_put_cstr(writer, "\\x");
        writer_put_char(writer, hex[(byte >> 4) & 0x0fu]);
        writer_put_char(writer, hex[byte & 0x0fu]);
    } else {
        writer_put_char(writer, (char)byte);
    }
}

void postshadow_format_escaped_line(core_str_t source, char *out, size_t cap, size_t *out_len) {
    print_writer writer = {out, cap, 0, false};
    for (size_t index = 0; index < source.len; index++) {
        put_escaped_byte(&writer, (unsigned char)source.ptr[index]);
        if (writer.overflow) break;
    }
    *out_len = writer.len;
}

static bool channel_has_activity(const postshadow_channel_counts *counts) {
    return counts->match != 0 || counts->text_differs != 0 || counts->time_differs != 0 ||
           counts->images_differs != 0 || counts->not_planned != 0 || counts->missing != 0 || counts->extra != 0;
}

static bool emit_counts_row(postshadow_sink sink, const char *label, const postshadow_channel_counts *counts) {
    char buf[256];
    print_writer writer = {buf, sizeof buf, 0, false};
    writer_pad_col(&writer, label, 16);
    writer_put_u64_col(&writer, counts->match, 7);
    writer_put_u64_col(&writer, counts->text_differs, 14);
    writer_put_u64_col(&writer, counts->time_differs, 14);
    writer_put_u64_col(&writer, counts->images_differs, 15);
    writer_put_u64_col(&writer, counts->not_planned, 13);
    writer_put_u64_col(&writer, counts->missing, 9);
    writer_put_u64_col(&writer, counts->extra, 7);
    if (writer.overflow) return false;
    return sink.write_line(sink.context, (core_str_t){buf, writer.len});
}

static void append_kind_word(print_writer *writer, bool *first, const char *word) {
    if (!*first) writer_put_char(writer, ',');
    *first = false;
    writer_put_cstr(writer, word);
}

static void append_diff_kinds(print_writer *writer, uint8_t mask) {
    bool first = true;
    if ((mask & POSTSHADOW_DIFF_TEXT) != 0) append_kind_word(writer, &first, "text_differs");
    if ((mask & POSTSHADOW_DIFF_TIME) != 0) append_kind_word(writer, &first, "time_differs");
    if ((mask & POSTSHADOW_DIFF_IMAGES) != 0) append_kind_word(writer, &first, "images_differ");
    if ((mask & POSTSHADOW_DIFF_NOT_PLANNED) != 0) append_kind_word(writer, &first, "not_planned");
    if ((mask & POSTSHADOW_DIFF_MISSING) != 0) append_kind_word(writer, &first, "missing");
    if ((mask & POSTSHADOW_DIFF_EXTRA) != 0) append_kind_word(writer, &first, "extra");
    if ((mask & POSTSHADOW_DIFF_CLOSED) != 0) append_kind_word(writer, &first, "closed_here");
    if ((mask & POSTSHADOW_DIFF_HELD) != 0) append_kind_word(writer, &first, "held_here");
}

typedef struct text_line_span {
    const char *label;
    core_str_t raw;
    uint32_t start;
    uint32_t len;
} text_line_span;

static bool emit_text_line(const postshadow_print_ctx *ctx, const text_line_span *span) {
    char *esc_buf = ctx->work->esc_buf;
    size_t esc_cap = sizeof ctx->work->esc_buf;
    size_t prefix_len = strlen(span->label);
    size_t esc_len = 0;
    core_str_t slice = {span->len > 0 ? span->raw.ptr + span->start : "", span->len};
    if (prefix_len >= esc_cap) return false;
    memcpy(esc_buf, span->label, prefix_len);
    postshadow_format_escaped_line(slice, esc_buf + prefix_len, esc_cap - prefix_len, &esc_len);
    return ctx->out_sink.write_line(ctx->out_sink.context, (core_str_t){esc_buf, prefix_len + esc_len});
}

static bool emit_show_text_lines(const postshadow_print_ctx *ctx, const postshadow_pair *pair) {
    core_str_t draft_text = {ctx->posts->texts[pair->draft_slot], ctx->posts->entries[pair->draft_slot].text_bytes};
    core_str_t pub_text = {ctx->work->exported.texts[pair->export_index],
                           ctx->work->exported.records[pair->export_index].text_bytes};
    postshadow_text_pair texts = {draft_text, pub_text};
    postshadow_text_diff tdiff;
    text_line_span draft_span;
    text_line_span pub_span;
    if (!postshadow_compare_texts(texts, &ctx->options->text, &ctx->work->text_scratch, &tdiff)) return false;
    draft_span = (text_line_span){"  draft: ", draft_text, tdiff.left_line_start, tdiff.left_line_len};
    pub_span = (text_line_span){"  published: ", pub_text, tdiff.right_line_start, tdiff.right_line_len};
    if (!emit_text_line(ctx, &draft_span)) return false;
    return emit_text_line(ctx, &pub_span);
}

static void postshadow_put_pair_id(const postshadow_pair *pair, print_writer *writer) {
    char hex[EDITORIAL_ID_BYTES * 2];
    if (pair->is_weekly != 0) {
        writer_put_char(writer, '-');
        return;
    }
    postshadow_hex_lower(pair->event_id, hex);
    writer_put_bytes(writer, hex, sizeof hex);
}

static void postshadow_put_pair_day(const postshadow_print_ctx *ctx, const postshadow_pair *pair, print_writer *writer) {
    char day_text[POSTSHADOW_DATE_TEXT_BYTES];
    post_local_date local;
    if (pair->is_weekly == 0 || !posting_zone_local_date(&ctx->work->zone, pair->ref_utc, &local)) return;
    postshadow_format_date(posting_zone_day_from_civil((int32_t)local.year, local.month, local.day), day_text);
    writer_put_cstr(writer, " day=");
    writer_put_cstr(writer, day_text);
}

static void postshadow_put_pair_off(const postshadow_pair *pair, print_writer *writer) {
    if ((pair->diff_mask & POSTSHADOW_DIFF_TIME) == 0) return;
    writer_put_cstr(writer, pair->is_sent_later != 0 ? " sent_later_min=" : " sent_earlier_min=");
    writer_put_u64(writer, (pair->time_off_s + 59u) / 60u);
}

static void postshadow_put_pair_closed(const postshadow_pair *pair, print_writer *writer) {
    char hex[EDITORIAL_ID_BYTES * 2];
    if ((pair->diff_mask & POSTSHADOW_DIFF_CLOSED) == 0) return;
    postshadow_hex_lower(pair->post_id, hex);
    writer_put_cstr(writer, " closed_post=");
    writer_put_bytes(writer, hex, sizeof hex);
}

static void postshadow_put_pair_held(const postshadow_pair *pair, print_writer *writer) {
    char hex[EDITORIAL_ID_BYTES * 2];
    if ((pair->diff_mask & POSTSHADOW_DIFF_HELD) == 0) return;
    postshadow_hex_lower(pair->post_id, hex);
    writer_put_cstr(writer, " held_post=");
    writer_put_bytes(writer, hex, sizeof hex);
}

static void format_pair_header(const postshadow_print_ctx *ctx, const postshadow_pair *pair, print_writer *writer) {
    char chan_label[POSTSHADOW_CHANNEL_LABEL_MAX];
    postshadow_put_pair_id(pair, writer);
    writer_put_char(writer, ' ');
    postshadow_format_channel_label(&ctx->report->channel_map, pair->channel, chan_label, sizeof chan_label);
    writer_put_cstr(writer, chan_label);
    writer_put_char(writer, ' ');
    writer_put_bytes(writer, pair->lang, EDITORIAL_LANG_BYTES);
    writer_put_char(writer, ' ');
    append_diff_kinds(writer, pair->diff_mask);
    if ((pair->diff_mask & POSTSHADOW_DIFF_TEXT) != 0) {
        writer_put_cstr(writer, " text_offset=");
        writer_put_u64(writer, pair->text_offset);
    }
    postshadow_put_pair_off(pair, writer);
    postshadow_put_pair_closed(pair, writer);
    postshadow_put_pair_held(pair, writer);
    postshadow_put_pair_day(ctx, pair, writer);
}

bool postshadow_print_pair_detail(const postshadow_print_ctx *ctx, const postshadow_pair *pair) {
    char buf[256];
    print_writer writer = {buf, sizeof buf, 0, false};
    format_pair_header(ctx, pair, &writer);
    if (writer.overflow || !ctx->out_sink.write_line(ctx->out_sink.context, (core_str_t){buf, writer.len})) {
        return false;
    }
    if (!ctx->options->show_text || (pair->diff_mask & POSTSHADOW_DIFF_TEXT) == 0) return true;
    return emit_show_text_lines(ctx, pair);
}

static bool print_table(const postshadow_report *report, postshadow_sink out_sink) {
    const char *header = "channel            match  text_differs  time_differs  images_differ  not_planned  missing  extra";
    char chan_label[POSTSHADOW_CHANNEL_LABEL_MAX];
    if (!postshadow_emit_cstr(out_sink, header)) return false;
    for (uint8_t index = 0; index < EDITORIAL_CHANNELS_MAX; index++) {
        if (!channel_has_activity(&report->per_channel[index])) continue;
        postshadow_format_channel_label(&report->channel_map, (uint8_t)(index + 1u), chan_label, sizeof chan_label);
        if (!emit_counts_row(out_sink, chan_label, &report->per_channel[index])) {
            return false;
        }
    }
    return emit_counts_row(out_sink, "total", &report->total);
}

static bool postshadow_emit_number(const postshadow_print_ctx *ctx, uint64_t number, const char *words) {
    char buf[192];
    print_writer writer = {buf, sizeof buf, 0, false};
    if (number == 0) return true;
    writer_put_u64(&writer, number);
    writer_put_cstr(&writer, words);
    return !writer.overflow && ctx->out_sink.write_line(ctx->out_sink.context, (core_str_t){buf, writer.len});
}

static bool postshadow_emit_when(const postshadow_print_ctx *ctx, bool is_so, const char *words) {
    return !is_so || postshadow_emit_cstr(ctx->out_sink, words);
}

static bool postshadow_emit_uncompared(const postshadow_print_ctx *ctx) {
    const postshadow_report *report = ctx->report;
    if (!postshadow_emit_when(ctx, postshadow_status_of(report) == POSTSHADOW_NOTHING,
                              "nothing was compared: neither a published record nor a planned post lies in what was asked")) return false;
    if (!postshadow_emit_number(ctx, report->outside_week, " published records lie outside the asked week")) return false;
    if (!postshadow_emit_number(ctx, report->replaced_planned,
                                " posts are planned here on a channel that --as replaces: not compared, and they would go out there too")) return false;
    if (!postshadow_emit_number(ctx, report->left_here, " posts here have no published record and lie in no compared week, or have no time")) return false;
    if (!postshadow_emit_number(ctx, report->sent_but_closed,
                                " published records are of posts that a person closed here: the other publisher sent them, Simple would not")) return false;
    if (!postshadow_emit_number(ctx, report->held_here,
                                " published records have a post here that was held, because its event changed or its yes ended: "
                                "Simple would have sent nothing")) return false;
    return postshadow_emit_number(ctx, report->closed_here, " posts are closed here (stale, rejected or withdrawn) and not compared");
}

static bool postshadow_emit_limits(const postshadow_print_ctx *ctx) {
    const postshadow_report *report = ctx->report;
    if (!postshadow_emit_number(ctx, (report->largest_off_s + 59u) / 60u, " min is the largest difference of time among the matches")) return false;
    return postshadow_emit_when(ctx, report->weekly_compared != 0,
                                "look at the phone: the picture, the links and the order of the nights are not compared by this tool");
}

static bool postshadow_emit_compared(const postshadow_print_ctx *ctx) {
    const postshadow_report *report = ctx->report;
    char buf[256];
    print_writer writer = {buf, sizeof buf, 0, false};
    writer_put_cstr(&writer, "compared: ");
    writer_put_u64(&writer, report->paired);
    writer_put_cstr(&writer, " pairs, planned in Simple (");
    writer_put_u64(&writer, (uint64_t)report->paired + report->total.extra);
    writer_put_cstr(&writer, " posts) with sent by the other publisher (");
    writer_put_u64(&writer, (uint64_t)report->paired + report->total.missing);
    writer_put_cstr(&writer, " records); what Simple itself sent or held back is not looked at");
    return !writer.overflow && ctx->out_sink.write_line(ctx->out_sink.context, (core_str_t){buf, writer.len});
}

static bool postshadow_emit_pairs(const postshadow_print_ctx *ctx) {
    if (ctx->options != NULL && ctx->options->counts_only) return true;
    for (uint32_t index = 0; index < ctx->report->pair_count; index++) {
        if (!postshadow_print_pair_detail(ctx, &ctx->report->pairs[index])) return false;
    }
    return true;
}

bool postshadow_print_report(const postshadow_print_ctx *ctx) {
    if (ctx == NULL || ctx->report == NULL || ctx->out_sink.write_line == NULL) return false;
    if (!print_table(ctx->report, ctx->out_sink)) return false;
    if (!postshadow_emit_uncompared(ctx) || !postshadow_emit_limits(ctx)) return false;
    return postshadow_emit_pairs(ctx) && postshadow_emit_compared(ctx);
}
