#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_glue.h"
#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

void gbp_parse_answer(const gbp_parse_input *input, gbp_parse_scratch *scratch, gbp_parsed *parsed) {
    void *raw;
    gbp_parse_work *work;
    if (parsed == NULL) return;
    memset(parsed, 0, sizeof *parsed);
    if (input == NULL || scratch == NULL) {
        parsed->result.outcome = OUTCALL_OUTCOME_BAD_ANSWER;
        return;
    }
    raw = scratch->bytes;
    work = raw;
    memset(work, 0, sizeof *work);
    if (input->answered.outcome != GBP_DRIVER_ANSWERED) {
        gbp_verdict_driver(input, parsed);
    } else if (input->operation == CHANNELS_OP_TOKEN_REFRESH) {
        gbp_verdict_refresh(input, parsed);
    } else {
        gbp_verdict_http(work, input, parsed);
    }
}

static bool answer_body_of(const ev_view *view, const outcall_answered *event, core_str_t *out) {
    uint32_t bytes = 0;
    const unsigned char *ptr;
    if (event->in_blob != 0) {
        ptr = ev_view_blob(view, event->blob_hash, &bytes);
        if (ptr == NULL) return false;
        *out = (core_str_t){(const char *)ptr, bytes};
        return true;
    }
    if (event->body_bytes == 0) {
        *out = (core_str_t){"", 0};
        return true;
    }
    ptr = ev_view_tail(view, &bytes);
    if (ptr == NULL || event->body_bytes > bytes) return false;
    *out = (core_str_t){(const char *)ptr, event->body_bytes};
    return true;
}

static gbp_parse_work *work_of(ev_out *out) {
    uint32_t bytes = 0;
    gbp_parse_work *work = ev_scratch(out, &bytes);
    if (work == NULL || bytes < sizeof *work) return NULL;
    return work;
}

static void decide_answered(const ev_view *view, gbp_parse_work *work, gbp_parse_input *input) {
    if (input->answered.outcome != GBP_DRIVER_ANSWERED) {
        gbp_verdict_driver(input, &work->detail);
    } else if (input->operation == CHANNELS_OP_TOKEN_REFRESH) {
        gbp_verdict_refresh(input, &work->detail);
    } else if (!answer_body_of(view, &input->answered, &input->body)) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, &work->detail);
    } else {
        gbp_verdict_http(work, input, &work->detail);
    }
}

void gbp_on_outcall_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const gbp_parse_state *state = gbp_read_calls(view);
    const gbp_parse_book *book = gbp_find_call(state, event->go_seq);
    gbp_parse_work *work = work_of(out);
    gbp_parse_input input;
    (void)head;
    if (book == NULL || book->answered != 0 || work == NULL) return;
    memset(&input, 0, sizeof input);
    input.answered = *event;
    input.operation = book->operation;
    memset(work, 0, sizeof *work);
    decide_answered(view, work, &input);
    (void)gbp_emit_result(out, &work->detail.result);
}
