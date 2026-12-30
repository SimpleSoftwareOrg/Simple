#include "systems/outside/icash/icash_parse_lines/src/icash_parse_lines_part.h"

#include <string.h>

static const unsigned char *body_of(const ev_view *view, const outcall_answered *event, uint32_t *bytes) {
    const unsigned char *data;
    *bytes = 0;
    if (event->in_blob != 0) return ev_view_blob(view, event->blob_hash, bytes);
    data = ev_view_tail(view, bytes);
    if (event->body_bytes > *bytes || data == NULL) return NULL;
    *bytes = event->body_bytes;
    return data;
}

static icash_lines_receipt *parsed(const ev_view *view, const outcall_answered *event, ev_out *out) {
    uint32_t room = 0;
    uint32_t bytes = 0;
    icash_parse_lines_scratch *scratch = ev_scratch(out, &room);
    const unsigned char *body = body_of(view, event, &bytes);
    if (scratch == NULL || room < sizeof *scratch || body == NULL) return NULL;
    if (icash_lines_parse(body, bytes, &scratch->receipt) != ICASH_LINES_OK) return NULL;
    return &scratch->receipt;
}

static uint32_t tail_of(uint8_t count) {
    uint32_t length = 0;
    for (uint8_t index = 0; index < count; index++) length += ICASH_PARSE_LINES_LINE_BYTES;
    return length;
}

static bool emit_part(const icash_lines_line *lines, const icash_parse_receipts_tills *tills, const mix_put_receipt_lines *head, ev_out *out) {
    mix_receipt_line line;
    unsigned char *payload = icash_parse_lines_emit_mix_put_receipt_lines(out, head, tail_of(head->line_count));
    if (payload == NULL) return false;
    for (uint32_t index = 0; index < head->line_count; index++) {
        icash_parse_lines_line(&lines[index], tills, &line);
        memcpy(payload + index * sizeof line, &line, sizeof line);
    }
    ev_commit(out);
    return true;
}

static void emit_lines(const icash_lines_receipt *receipt, const icash_parse_receipts_tills *tills, ev_out *out) {
    mix_put_receipt_lines head;
    uint32_t left = icash_lines_count(receipt);
    if (!icash_parse_lines_head(receipt, tills, &head)) return;
    for (head.part = 0; head.part < head.parts; head.part++) {
        head.line_count = (left < MIX_LINES_MAX ? left : MIX_LINES_MAX) & UINT8_MAX;
        if (!emit_part(&receipt->lines[head.part * MIX_LINES_MAX], tills, &head, out)) return;
        left -= head.line_count;
    }
}

void icash_parse_lines_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const icash_parse_lines_go *sent = icash_parse_lines_go_of(icash_parse_lines_read_gos(view), event->go_seq);
    const icash_lines_receipt *receipt;
    (void)head;
    if (sent == NULL || event->outcome != ICASH_PARSE_LINES_DRIVER_ANSWERED || event->status != ICASH_PARSE_LINES_HTTP_OK) return;
    receipt = parsed(view, event, out);
    if (receipt == NULL || receipt->operation != sent->receipt) return;
    emit_lines(receipt, icash_parse_lines_read_tills(view), out);
}
