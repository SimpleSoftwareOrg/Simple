#include "lib/base/core/narrow.h"
#include "lib/ds/shrun/src/shrun_internal.h"

bool shrun_push(shrun *run, uint16_t node, const shrun_frame *parent) {
    shrun_frame *frame = NULL;
    uint16_t at = 0;
    if (run->depth >= SHRUN_FRAMES || !core_narrow_u16(node + 1u, &at) || at > SHLINE_NODES) return shrun_other(run);
    frame = &run->frames[run->depth];
    *frame = (shrun_frame){
        .stage = SHRUN_OPEN,
        .node = node,
        .at = at,
        .input_of = parent->input_of,
        .sinks = {parent->sinks[0], parent->sinks[1]},
        .old_mark = run->mark,
        .words_from = run->word_count,
        .letters_from = run->letter_count,
        .high = run->high,
    };
    run->depth++;
    return true;
}

bool shrun_close(shrun *run) {
    shrun_frame *frame = &run->frames[run->depth - 1u];
    while (frame->captures != 0) {
        const shrun_capture *capture = &run->captures[run->capture_count - 1u];
        frame->captures--;
        run->capture_count--;
        if (capture->is_file && !shrun_change_close_capture(run, capture)) return false;
        run->low = capture->from;
    }
    run->high = frame->high;
    run->word_count = frame->words_from;
    run->letter_count = frame->letters_from;
    run->depth--;
    return true;
}

bool shrun_refused(shrun *run, shrun_frame *frame) {
    if (run->call.line->nodes[frame->node].kind != SHLINE_COMMAND) return shrun_other(run);
    run->status = 1;
    return shrun_close(run);
}

bool shrun_list_step(shrun *run, shrun_frame *frame) {
    const shline_node *nodes = run->call.line->nodes;
    uint16_t child = frame->at;
    shline_join join = SHLINE_ALWAYS;
    if (child == nodes[frame->node].end) return shrun_close(run);
    frame->at = nodes[child].end;
    join = nodes[child].join;
    if (join == SHLINE_AND && run->status != 0) return true;
    if (join == SHLINE_OR && run->status == 0) return true;
    return shrun_push(run, child, frame);
}

static bool pipe_begin(shrun *run, shrun_frame *frame, bool many) {
    frame->old_status = run->status;
    frame->old_mark = run->mark;
    frame->mark = core_at_most_u8(run->variable_count, SHRUN_VARIABLES);
    if (many) run->mark = frame->mark;
    frame->stage = SHRUN_BODY;
    return true;
}

static bool pipe_finish(shrun *run, shrun_frame *frame, bool many, bool negated) {
    if (many) run->mark = frame->old_mark;
    if (negated) run->status = run->status == 0 ? 1u : 0u;
    return shrun_close(run);
}

static bool pipe_next(shrun *run, shrun_frame *frame, const shline_node *pipe, uint16_t child) {
    int8_t sink = -1;
    frame->at = run->call.line->nodes[child].end;
    run->status = frame->old_status;
    if (!shrun_push(run, child, frame)) return false;
    if (frame->at == pipe->end) return true;
    if (!shrun_open_capture(run, (core_str_t){0}, false, &sink)) return false;
    frame->captures = 1;
    run->frames[run->depth - 1u].sinks[0] = sink;
    return true;
}

bool shrun_pipe_step(shrun *run, shrun_frame *frame) {
    const shline_node *nodes = run->call.line->nodes;
    const shline_node *pipe = &nodes[frame->node];
    bool many = nodes[frame->node + 1u].end != pipe->end;
    if (frame->stage == SHRUN_OPEN) {
        pipe_begin(run, frame, many);
    } else if (many) {
        shrun_value_rewind(run, frame->mark);
    }
    if (frame->captures != 0) {
        shrun_turn_over(run, frame);
        frame->captures = 0;
    }
    if (frame->at == pipe->end) return pipe_finish(run, frame, many, pipe->negated);
    return pipe_next(run, frame, pipe, frame->at);
}

bool shrun_step(shrun *run) {
    shrun_frame *frame = &run->frames[run->depth - 1u];
    shline_kind kind = run->call.line->nodes[frame->node].kind;
    if (kind == SHLINE_LIST) return shrun_list_step(run, frame);
    if (kind == SHLINE_PIPE) return shrun_pipe_step(run, frame);
    if (kind == SHLINE_COMMAND) return shrun_command_step(run, frame);
    if (kind == SHLINE_GROUP) return shrun_group_step(run, frame);
    if (kind == SHLINE_FOR) return shrun_for_step(run, frame);
    if (kind == SHLINE_IF) return shrun_if_step(run, frame);
    return shrun_other(run);
}
