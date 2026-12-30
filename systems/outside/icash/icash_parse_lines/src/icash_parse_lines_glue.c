#include <stddef.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_lines/src/icash_parse_lines_glue.h"

static void icash_parse_lines_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                             ev_out *out) {
    outcall_answered event;
    memcpy(&event, payload, sizeof event);
    icash_parse_lines_on_answered(view, head, &event, out);
}

static void icash_parse_lines_gos_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    icash_parse_lines_gos_on_go(state, head, &event);
}

static void icash_parse_lines_gos_thunk_put(void *state, const ev_head *head, const unsigned char *payload) {
    mix_put_receipt_lines event;
    memcpy(&event, payload, sizeof event);
    icash_parse_lines_gos_on_put(state, head, &event);
}

static const ev_emit icash_parse_lines_answered_emits[] = {
    {.kind = OUTSIDE_FOREIGN_MIX_PUT_RECEIPT_LINES, .most = ICASH_PARSE_LINES_PARTS, .entry = &mix_put_receipt_lines_entry},
};

static const ev_handler icash_parse_lines_handlers[] = {
    {.kind = ICASH_OUTCALL_ANSWERED, .least = sizeof(outcall_answered), .entry = &outcall_answered_entry,
     .handle = icash_parse_lines_thunk_answered, .emits = icash_parse_lines_answered_emits,
     .emit_count = sizeof icash_parse_lines_answered_emits / sizeof icash_parse_lines_answered_emits[0]},
};

static const ev_fold icash_parse_lines_gos_folds[] = {
    {.kind = ICASH_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry, .fold = icash_parse_lines_gos_thunk_go},
    {.kind = OUTSIDE_FOREIGN_MIX_PUT_RECEIPT_LINES, .least = sizeof(mix_put_receipt_lines), .entry = &mix_put_receipt_lines_entry,
     .fold = icash_parse_lines_gos_thunk_put},
};

static const ev_selector icash_parse_lines_selectors[] = {
    {.name = "icash.lines", .offset = offsetof(icash_parse_lines_state, gos), .bytes = sizeof(icash_parse_lines_gos),
     .folds = icash_parse_lines_gos_folds, .fold_count = sizeof icash_parse_lines_gos_folds / sizeof icash_parse_lines_gos_folds[0]},
};

static const ev_read icash_parse_lines_reads[] = {
    {.selector = "icash.lines", .bytes = sizeof(icash_parse_lines_gos)},
    {.selector = "icash.tills", .bytes = sizeof(icash_parse_receipts_tills)},
};

const ev_module icash_parse_lines_module = {
    .name = "icash.parse_lines",
    .handlers = icash_parse_lines_handlers,
    .handler_count = sizeof icash_parse_lines_handlers / sizeof icash_parse_lines_handlers[0],
    .reads = icash_parse_lines_reads,
    .read_count = sizeof icash_parse_lines_reads / sizeof icash_parse_lines_reads[0],
    .selectors = icash_parse_lines_selectors,
    .selector_count = sizeof icash_parse_lines_selectors / sizeof icash_parse_lines_selectors[0],
    .state_bytes = sizeof(icash_parse_lines_state),
    .scratch_bytes = sizeof(icash_parse_lines_scratch),
};

const icash_parse_lines_gos *icash_parse_lines_read_gos(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(icash_parse_lines_gos));
}

const icash_parse_receipts_tills *icash_parse_lines_read_tills(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(icash_parse_receipts_tills));
}

unsigned char *icash_parse_lines_emit_mix_put_receipt_lines(ev_out *out, const mix_put_receipt_lines *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, OUTSIDE_FOREIGN_MIX_PUT_RECEIPT_LINES, ICASH_PARSE_LINES_HEAD_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
