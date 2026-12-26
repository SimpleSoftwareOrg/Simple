#include <string.h>

#include "lib/mod/explore/explorebook/src/explorebook_part.h"

void explorebook_refuse(const explorebook_step_ctx *ctx, uint8_t reason, const explorebook_refusal_args *args) {
    explore_refused event;
    memset(&event, 0, sizeof event);
    event.about = ctx->head->seq;
    event.cause = args->cause;
    event.answer_to = args->answer_to;
    event.target = args->target;
    event.person = args->person;
    event.what = ctx->what;
    event.reason = reason;
    (void)explorebook_emit_refused(ctx->out, &event);
}

bool explorebook_send_case_opened(ev_out *out, const explore_case_opened *event, const unsigned char *tail,
                                  uint32_t tail_bytes) {
    unsigned char *dst = explorebook_emit_case_opened(out, event, tail_bytes);
    if (dst == NULL) return false;
    if (tail_bytes > 0) memcpy(dst, tail, tail_bytes);
    ev_commit(out);
    return true;
}

explorebook_scratch *explorebook_take_scratch(ev_out *out, const explorebook_book *book) {
    uint32_t bytes = 0;
    explorebook_scratch *scratch = ev_scratch(out, &bytes);
    if (book == NULL || scratch == NULL || bytes < sizeof *scratch) return NULL;
    memcpy(&scratch->after, book, sizeof scratch->after);
    return scratch;
}

ev_bytes explorebook_view_tail(const ev_view *view) {
    uint32_t len = 0;
    const unsigned char *bytes = ev_view_tail(view, &len);
    return (ev_bytes){.bytes = bytes, .len = len};
}
