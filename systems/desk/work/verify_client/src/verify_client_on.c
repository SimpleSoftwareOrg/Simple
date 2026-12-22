#include <string.h>

#include "systems/desk/work/verify_answer/verify_answer.h"
#include "systems/desk/work/verify_client/src/verify_client_internal.h"
#include "systems/desk/work/verify_question/verify_question.h"

static void verify_client_emit_want_call(const verify_client_state *state, const verify_client_arg *arg,
                                         ev_out *out) {
    outcall_want want = {.call = state->next_call == 0u ? 1u : state->next_call,
                         .service = VERIFY_CLIENT_SERVICE, .operation = VERIFY_CLIENT_OPERATION,
                         .budget_ms = VERIFY_CLIENT_BUDGET_MS, .attempts_max = 1u};
    memcpy(want.arg, arg, sizeof want.arg);
    (void)verify_client_emit_want(out, &want);
}

void verify_client_local_emit_model(const verify_client_state *state, const ev_view *view,
                                    const uint8_t *frame_hash, ev_out *out) {
    verify_client_arg arg = {0};
    if (state == NULL || state->codec == NULL) return;
    if (verify_client_slot_free(state) >= VERIFY_CLIENT_QUEUE) return;
    if (!verify_client_rules_frame_blob_bytes(view, frame_hash, VERIFY_CLIENT_FRAME_MAX, &arg.frame_bytes)) return;
    verify_client_emit_want_call(state, &arg, out);
}

void verify_client_local_emit_model_pending(const verify_client_state *state, ev_out *out) {
    verify_client_arg arg = {0};
    if (state == NULL || state->codec == NULL) return;
    if (verify_client_slot_free(state) >= VERIFY_CLIENT_QUEUE) return;
    arg.frame_bytes = state->pending.frame_bytes;
    verify_client_emit_want_call(state, &arg, out);
}

void verify_client_on_ask(const ev_view *view, const ev_head *head, const work_verify_asked *event, ev_out *out) {
    const verify_client_state *state = verify_client_read_state(view);
    verify_client_local_target target;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (!verify_client_rules_asked_fields_ok(event)) return;
    if (verify_client_control_record(state, event) != NULL) {
        if (state->pending.active == 0u) verify_client_control_on_ask(state, view, event, out);
        return;
    }
    if (verify_client_local_path(state, event, &target)) {
        if (state->pending.active == 0u) (void)verify_client_local_emit_ask(state, event, target.position, out);
        return;
    }
    if (state->codec == NULL || !verify_client_rules_asked_ok(event)) return;
    verify_client_local_emit_model(state, view, event->frame_hash, out);
}

void verify_client_on_preview_ask(const ev_view *view, const ev_head *head,
                                  const work_preview_asked *event, ev_out *out) {
    const verify_client_state *state = verify_client_read_state(view);
    verify_client_arg arg = {0};
    (void)head;
    if (state == NULL || state->codec == NULL || !verify_client_rules_preview_ok(event)) return;
    if (verify_client_slot_free(state) >= VERIFY_CLIENT_QUEUE) return;
    if (!verify_client_rules_frame_blob_bytes(view, event->frame_hash, VERIFY_CLIENT_FRAME_MAX, &arg.frame_bytes)) return;
    if (!verify_client_rules_field_blob_bytes(view, event->field_hash, VERIFY_CLIENT_FIELD_MAX, &arg.field_bytes)) return;
    verify_client_emit_want_call(state, &arg, out);
}

typedef struct verify_client_go_ctx {
    const verify_client_state *state;
    const verify_client_item *item;
    const ev_head *head;
    const outcall_go *event;
    verify_client_build_room *room;
} verify_client_go_ctx;

static verify_question_target *verify_client_target_of(const verify_client_item *item, verify_question_target *target) {
    memset(target, 0, sizeof *target);
    if (item->question_kind == WORK_QKIND_PREVIEW) {
        target->field_code = item->field_code;
        return target;
    }
    if (item->question_code != WORK_QID_LOCATE_CONTROL) return NULL;
    if (item->label_len > WORK_CONTROL_LABEL_BYTES) return NULL;
    target->label = (core_str_t){item->label, item->label_len};
    return target;
}

static bool verify_client_question_of(const verify_client_item *item, unsigned char *buffer, uint32_t capacity,
                                      verify_client_question *question) {
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    verify_question_target target;
    verify_question_target *target_ptr = verify_client_target_of(item, &target);
    verify_question_output output = {.buffer = (char *)buffer, .capacity = capacity};
    if (verify_question_build(item->question_code, &region, target_ptr, &output) != VERIFY_QUESTION_OK) {
        return false;
    }
    question->question_code = item->question_code;
    question->question_kind = item->question_kind;
    question->field_code = item->field_code;
    question->reserved = 0u;
    question->prefix = (core_str_t){(const char *)buffer, output.prefix_bytes};
    question->suffix = output.suffix_bytes == 0u ? (core_str_t){NULL, 0u}
                                                 : (core_str_t){(const char *)buffer + output.prefix_bytes,
                                                                output.suffix_bytes};
    return true;
}

static void verify_client_refs_of(const verify_client_item *item,
                                  verify_client_blob_ref *frame, verify_client_blob_ref *field) {
    memset(frame, 0, sizeof *frame);
    memset(field, 0, sizeof *field);
    memcpy(frame->hash, item->frame_hash, WORK_HASH_BYTES);
    frame->bytes = item->frame_bytes;
    if (item->question_kind != WORK_QKIND_PREVIEW) return;
    memcpy(field->hash, item->field_hash, WORK_HASH_BYTES);
    field->bytes = item->field_bytes;
}

static verify_client_build_input verify_client_build_input_of(const verify_client_go_ctx *ctx,
                                                              const verify_client_question *question,
                                                              const verify_client_blob_ref *frame,
                                                              const verify_client_blob_ref *field) {
    uint32_t budget_ms = ctx->event->budget_ms <= OUTCALL_BUDGET_MAX_MS
                             ? ctx->event->budget_ms : OUTCALL_BUDGET_MAX_MS;
    return (verify_client_build_input){
        .starts = ctx->event->starts, .go_seq = ctx->head->seq, .start_by_us = ctx->event->start_by_us,
        .deadline_us = ctx->event->deadline_us, .budget_ms = budget_ms, .call = ctx->event->call,
        .service = ctx->event->service, .operation = ctx->event->operation, .question = question,
        .frame = frame, .field = field, .secret_name = core_str_from_cstr("DESK_VERIFIER_KEY")};
}

static bool verify_client_call_build(const verify_client_go_ctx *ctx, verify_client_build_output *built) {
    verify_client_question question;
    verify_client_blob_ref frame;
    verify_client_blob_ref field;
    verify_client_build_input input;
    if (!verify_client_question_of(ctx->item, ctx->room->question, VERIFY_CLIENT_QUESTION_MAX, &question)) return false;
    verify_client_refs_of(ctx->item, &frame, &field);
    input = verify_client_build_input_of(ctx, &question, &frame, &field);
    memset(built, 0, sizeof *built);
    built->tail = ctx->room->tail;
    built->tail_cap = VERIFY_CLIENT_TAIL_MAX;
    if (!ctx->state->codec->build_request(&input, ctx->room->scratch, VERIFY_CLIENT_BUILD_SCRATCH, built)) return false;
    verify_client_rules_fill_go_fields(&built->fixed, ctx->head, ctx->event);
    return verify_client_rules_build_valid(&built->fixed, built->tail, built->tail_bytes, built->tail_cap);
}

static void verify_client_emit_built(ev_out *out, const verify_client_build_output *built) {
    unsigned char *tail = verify_client_emit_request_blobs(out, &built->fixed, built->tail_bytes);
    if (tail == NULL) return;
    if (built->tail_bytes > 0u) memcpy(tail, built->tail, built->tail_bytes);
    ev_commit(out);
}

static void verify_client_emit_refused(const ev_head *head, ev_out *out) {
    outcall_result result = {.go_seq = head->seq, .outcome = OUTCALL_OUTCOME_REFUSED, .exchanged = 0u};
    (void)verify_client_emit_result(out, &result);
}

static const verify_client_item *verify_client_go_item(const verify_client_state *state, const outcall_go *event) {
    uint16_t slot;
    if (state == NULL || state->codec == NULL || event == NULL) return NULL;
    if (event->service != VERIFY_CLIENT_SERVICE || event->operation != VERIFY_CLIENT_OPERATION) return NULL;
    slot = verify_client_slot_call(state, event->call);
    if (slot >= VERIFY_CLIENT_QUEUE) return NULL;
    if (state->items[slot].answered != 0u || state->items[slot].go_seq != 0u) return NULL;
    return &state->items[slot];
}

void verify_client_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const verify_client_state *state = verify_client_read_state(view);
    const verify_client_item *item = verify_client_go_item(state, event);
    uint32_t room_bytes = 0u;
    verify_client_build_room *room = ev_scratch(out, &room_bytes);
    verify_client_go_ctx ctx;
    if (item == NULL) return;
    if (item->expired != 0u || room == NULL || room_bytes < sizeof *room) {
        verify_client_emit_refused(head, out);
        return;
    }
    ctx = (verify_client_go_ctx){.state = state, .item = item, .head = head, .event = event, .room = room};
    if (!verify_client_call_build(&ctx, &room->built)) {
        verify_client_emit_refused(head, out);
        return;
    }
    verify_client_emit_built(out, &room->built);
}

static verify_client_parse_input verify_client_parse_in_of(ev_out *out, core_str_t body, uint16_t status) {
    uint32_t scratch_bytes = 0u;
    unsigned char *scratch = ev_scratch(out, &scratch_bytes);
    return (verify_client_parse_input){
        .body = body, .scratch = scratch, .scratch_bytes = scratch_bytes, .http_status = status, .reserved = 0u};
}

static void verify_client_answer_result(uint8_t question_code, const verify_client_parse_output *parsed,
                                        verify_answer_result *answer) {
    memset(answer, 0, sizeof *answer);
    if (parsed == NULL) {
        answer->answer_code = WORK_VERIFY_BAD_REPLY;
        return;
    }
    if (parsed->refused != 0u) {
        answer->answer_code = WORK_VERIFY_REFUSED;
        return;
    }
    if (!verify_answer_parse(question_code, NULL, parsed->reply, answer)) {
        answer->answer_code = WORK_VERIFY_BAD_REPLY;
    }
}

static void verify_client_fill_replied(const verify_client_item *item, const verify_answer_result *answer,
                                       work_verify_replied *replied) {
    memset(replied, 0, sizeof *replied);
    memcpy(replied->frame_hash, item->frame_hash, WORK_HASH_BYTES);
    replied->run_id = item->run_id;
    replied->step_index = item->step_index;
    replied->point_x = answer->point_x;
    replied->point_y = answer->point_y;
    replied->question_code = item->question_code;
    replied->answer_code = answer->answer_code;
    replied->question_kind = item->question_kind;
}

static void verify_client_fill_usage(const verify_client_item *item, const verify_client_parse_output *parsed,
                                     const verify_answer_result *answer, work_verify_usage *usage) {
    memset(usage, 0, sizeof *usage);
    memcpy(usage->frame_hash, item->frame_hash, WORK_HASH_BYTES);
    usage->run_id = item->run_id;
    if (parsed != NULL) {
        usage->tokens_in = parsed->tokens_in;
        usage->tokens_out = parsed->tokens_out;
    }
    usage->step_index = item->step_index;
    usage->question_code = item->question_code;
    usage->answer_code = answer->answer_code;
}

static void verify_client_emit_work(const verify_client_item *item, const verify_client_parse_output *parsed,
                                    const verify_answer_result *answer, ev_out *out) {
    work_verify_replied replied;
    work_verify_usage usage;
    verify_client_fill_replied(item, answer, &replied);
    (void)verify_client_emit_replied(out, &replied);
    verify_client_fill_usage(item, parsed, answer, &usage);
    (void)verify_client_emit_usage(out, &usage);
}

static void verify_client_emit_answer(const verify_client_item *item, const verify_client_parse_output *parsed,
                                      ev_out *out, outcall_result *result) {
    verify_answer_result answer;
    verify_client_answer_result(item->question_code, parsed, &answer);
    verify_client_emit_work(item, parsed, &answer, out);
    if (parsed == NULL) result->outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    else if (parsed->refused != 0u) result->outcome = OUTCALL_OUTCOME_REFUSED;
    else result->outcome = OUTCALL_OUTCOME_OK;
    (void)verify_client_emit_result(out, result);
}

void verify_client_on_answered(const ev_view *view, const ev_head *head,
                               const outcall_answered_blobs *event, ev_out *out) {
    const verify_client_state *state = verify_client_read_state(view);
    verify_client_parse_input parse_input = {0};
    verify_client_parse_output parsed = {0};
    outcall_result result;
    uint16_t slot;
    (void)head;
    if (state == NULL || state->codec == NULL || event == NULL) return;
    slot = verify_client_slot_go(state, event->go_seq);
    if (slot >= VERIFY_CLIENT_QUEUE) return;
    verify_client_rules_result_of_driver(event, &result);
    if (!verify_client_rules_answer_body(state->items[slot].expired, view, event, &parse_input.body)) {
        (void)verify_client_emit_result(out, &result);
        return;
    }
    parse_input = verify_client_parse_in_of(out, parse_input.body, event->status);
    verify_client_emit_answer(&state->items[slot],
                              state->codec->parse_answer(&parse_input, &parsed) ? &parsed : NULL, out, &result);
}
