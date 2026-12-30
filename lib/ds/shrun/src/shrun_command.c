#include "lib/base/core/narrow.h"
#include "lib/ds/shrun/src/shrun_internal.h"

static bool expand_command(shrun *run, shrun_frame *frame) {
    const shline_node *nodes = run->call.line->nodes;
    uint32_t limit = frame->words_from + SHRUN_ARGUMENTS;
    uint16_t spot = 0;
    if (!core_narrow_u16(frame->node + 1u, &spot) || spot > SHLINE_NODES) return shrun_other(run);
    if (limit > SHRUN_WORDS) limit = SHRUN_WORDS;
    while (spot < nodes[frame->node].end) {
        if (nodes[spot].kind == SHLINE_WORD && !shrun_expand_word(run, spot, limit)) return false;
        spot = nodes[spot].end;
    }
    frame->words_count = run->word_count - frame->words_from;
    return true;
}

static bool apply_assigns(shrun *run, const shrun_frame *frame) {
    const shline_node *nodes = run->call.line->nodes;
    uint16_t spot = 0;
    if (!core_narrow_u16(frame->node + 1u, &spot) || spot > SHLINE_NODES) return shrun_other(run);
    while (spot < nodes[frame->node].end) {
        if (nodes[spot].kind == SHLINE_ASSIGN) {
            core_str_t name = shline_text(run->call.line, spot);
            if (!shrun_node_text(run, spot)) return false;
            if (!shrun_value_set(run, name, (core_str_t){run->text, run->text_length})) return false;
        }
        spot = nodes[spot].end;
    }
    return true;
}

static bool allowed_prefix(core_str_t name, core_str_t value) {
    bool is_locale = core_str_eq(name, core_str_from_cstr("LC_ALL"));
    is_locale = is_locale || core_str_eq(name, core_str_from_cstr("LANG"));
    is_locale = is_locale || core_str_eq(name, core_str_from_cstr("LC_COLLATE"));
    return is_locale && core_str_eq(value, core_str_from_cstr("C"));
}

static bool check_assigns(shrun *run, const shrun_frame *frame) {
    const shline_node *nodes = run->call.line->nodes;
    uint16_t spot = 0;
    if (!core_narrow_u16(frame->node + 1u, &spot) || spot > SHLINE_NODES) return shrun_other(run);
    while (spot < nodes[frame->node].end) {
        if (nodes[spot].kind == SHLINE_ASSIGN) {
            core_str_t name = shline_text(run->call.line, spot);
            if (!shrun_node_text(run, spot)) return false;
            if (!allowed_prefix(name, (core_str_t){run->text, run->text_length})) return shrun_other(run);
        }
        spot = nodes[spot].end;
    }
    return true;
}

static const shrun_word *find_word(const shrun *run, core_str_t name) {
    for (size_t index = 0; index < run->call.count; index++) {
        if (core_str_eq(name, run->call.words[index].name)) return &run->call.words[index];
    }
    return NULL;
}

static bool start_tool(shrun *run, shrun_frame *frame) {
    const shrun_input *input = shrun_input_of(run, frame);
    shrun_ask ask = {
        .words = run->words + frame->words_from,
        .count = frame->words_count,
        .input = input->text,
        .place = run->call.place,
        .tree = run,
        .has_input = input->given,
        .input_is_file = input->is_file,
    };
    frame->word->tool->begin(frame->word->tool->context, &ask);
    frame->stage = SHRUN_TOOL;
    return true;
}

static bool command_assign_only(shrun *run, shrun_frame *frame) {
    if (!apply_assigns(run, frame)) return false;
    if (!shrun_open_redirects(run, frame)) {
        return run->answer == SHRUN_MORE ? shrun_refused(run, frame) : false;
    }
    run->status = 0;
    return shrun_close(run);
}

static bool command_open(shrun *run, shrun_frame *frame) {
    if (!expand_command(run, frame)) return false;
    if (frame->words_count == 0) return command_assign_only(run, frame);
    if (!shrun_open_redirects(run, frame)) {
        return run->answer == SHRUN_MORE ? shrun_refused(run, frame) : false;
    }
    if (!check_assigns(run, frame)) return false;
    frame->word = find_word(run, run->words[frame->words_from]);
    if (frame->word == NULL || frame->word->tool == NULL) return shrun_other(run);
    return start_tool(run, frame);
}

static bool take_changes(shrun *run, const shrun_frame *frame, size_t count) {
    const shrun_tool *tool = frame->word->tool;
    core_str_t name = run->words[frame->words_from];
    run->defer_drop = count > 1u;
    for (size_t index = 0; index < count; index++) {
        shrun_change change = {0};
        if (!tool->change(tool->context, index, &change) || !shrun_change_take(run, &change, name)) {
            run->defer_drop = false;
            return run->answer == SHRUN_MORE ? shrun_other(run) : false;
        }
    }
    run->defer_drop = false;
    if (count > 1u) shrun_change_drop_unused(run);
    return true;
}

static bool is_busy_input(shrun *run, const shrun_input *input) {
    if (!input->is_file || input->path[0] == 0) return false;
    return shrun_tree_open_busy(run, core_str_from_cstr(input->path));
}

static bool take_input_use(shrun *run, shrun_input *input) {
    if (is_busy_input(run, input)) return shrun_other(run);
    if (input->text.len != 0) {
        if (input->used) return shrun_other(run);
        input->used = true;
    }
    return true;
}

static bool finish_tool(shrun *run, const shrun_frame *frame) {
    const shrun_tool *tool = frame->word->tool;
    shrun_input *input = shrun_input_of(run, frame);
    shrun_end done = {0};
    tool->end(tool->context, &done);
    shrun_spend(run, done.work != 0 ? done.work : 1u);
    if (done.used_input && !take_input_use(run, input)) return false;
    run->status = done.exit_code;
    if (frame->word->changes && !take_changes(run, frame, done.changes)) return false;
    return shrun_close(run);
}

static bool take_spoken(shrun *run, const shrun_frame *frame) {
    for (size_t channel = 0; channel < SHRUN_CHANNELS; channel++) {
        core_str_t text = {run->chunk[channel], run->spoken[channel].length};
        run->spoken[channel].length = 0;
        if (!shrun_write_sink(run, frame->sinks[channel], text)) return false;
    }
    return true;
}

static bool command_tool(shrun *run, const shrun_frame *frame) {
    const shrun_tool *tool = frame->word->tool;
    shrun_answer answer = tool->turn(tool->context, run->left, &run->spoken[0], &run->spoken[1]);
    if (run->answer != SHRUN_MORE) return false;
    if (answer == SHRUN_NOT_OURS) return shrun_other(run);
    if (answer == SHRUN_STOPPED) return shrun_stop(run, "stopped by word");
    if (!take_spoken(run, frame)) return false;
    if (answer == SHRUN_MORE) {
        run->left = 0;
        return true;
    }
    if (answer == SHRUN_FULL) return true;
    return finish_tool(run, frame);
}

bool shrun_command_step(shrun *run, shrun_frame *frame) {
    if (frame->stage == SHRUN_OPEN) return command_open(run, frame);
    return command_tool(run, frame);
}
