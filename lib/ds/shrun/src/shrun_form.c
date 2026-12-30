#include "lib/base/core/narrow.h"
#include "lib/ds/shrun/src/shrun_internal.h"

static bool expand_children(shrun *run, uint16_t form, uint32_t limit) {
    const shline_node *nodes = run->call.line->nodes;
    uint16_t spot = 0;
    if (!core_narrow_u16(form + 1u, &spot) || spot > SHLINE_NODES) return shrun_other(run);
    while (spot < nodes[form].end) {
        if (nodes[spot].kind == SHLINE_WORD && !shrun_expand_word(run, spot, limit)) return false;
        spot = nodes[spot].end;
    }
    return true;
}

typedef enum form_list { CONDITION_LIST, THEN_LIST, ELSE_LIST, FORM_LISTS } form_list;

enum { IF_LISTS_LEAST = THEN_LIST + 1 };

static size_t list_children(const shline *line, uint16_t form, uint16_t lists[FORM_LISTS]) {
    size_t count = 0;
    uint16_t spot = 0;
    if (!core_narrow_u16(form + 1u, &spot) || spot > SHLINE_NODES) return 0;
    while (spot < line->nodes[form].end) {
        if (line->nodes[spot].kind == SHLINE_LIST && count < FORM_LISTS) {
            lists[count] = spot;
            count++;
        }
        spot = line->nodes[spot].end;
    }
    return count;
}

bool shrun_group_step(shrun *run, shrun_frame *frame) {
    if (frame->stage == SHRUN_BODY) {
        shrun_value_rewind(run, frame->mark);
        run->mark = frame->old_mark;
        return shrun_close(run);
    }
    frame->stage = SHRUN_BODY;
    if (!shrun_open_redirects(run, frame)) {
        return run->answer == SHRUN_MORE ? shrun_refused(run, frame) : false;
    }
    frame->old_mark = run->mark;
    frame->mark = core_at_most_u8(run->variable_count, SHRUN_VARIABLES);
    run->mark = frame->mark;
    uint16_t child = 0;
    if (!core_narrow_u16(frame->node + 1u, &child) || child >= SHLINE_NODES) return shrun_other(run);
    return shrun_push(run, child, frame);
}

static bool for_open(shrun *run, shrun_frame *frame) {
    if (!shrun_open_redirects(run, frame)) {
        return run->answer == SHRUN_MORE ? shrun_refused(run, frame) : false;
    }
    if (!expand_children(run, frame->node, SHRUN_WORDS)) return false;
    frame->words_count = run->word_count - frame->words_from;
    frame->stage = SHRUN_BODY;
    if (frame->words_count == 0) run->status = 0;
    return true;
}

bool shrun_for_step(shrun *run, shrun_frame *frame) {
    uint16_t lists[FORM_LISTS] = {0};
    core_str_t name = {0};
    if (frame->stage == SHRUN_OPEN) {
        if (!for_open(run, frame)) return false;
        if (frame->words_count == 0) return shrun_close(run);
    }
    if (frame->turn == frame->words_count) return shrun_close(run);
    run->turns++;
    if (run->turns > SHRUN_TURNS) return shrun_stop(run, "more than 10000 turns of its loops");
    name = shline_text(run->call.line, frame->node);
    if (!shrun_value_set(run, name, run->words[frame->words_from + frame->turn])) return false;
    frame->turn++;
    if (list_children(run->call.line, frame->node, lists) == 0) return shrun_other(run);
    return shrun_push(run, lists[0], frame);
}

bool shrun_if_step(shrun *run, shrun_frame *frame) {
    uint16_t lists[FORM_LISTS] = {0};
    size_t count = list_children(run->call.line, frame->node, lists);
    if (count < IF_LISTS_LEAST) return shrun_other(run);
    if (frame->stage == SHRUN_OPEN) {
        if (!shrun_open_redirects(run, frame)) {
            return run->answer == SHRUN_MORE ? shrun_refused(run, frame) : false;
        }
        frame->stage = SHRUN_CHOOSE;
        return shrun_push(run, lists[0], frame);
    }
    if (frame->stage == SHRUN_CHOOSE) {
        size_t pick = run->status == 0 ? THEN_LIST : ELSE_LIST;
        frame->stage = SHRUN_BODY;
        if (pick < count) return shrun_push(run, lists[pick], frame);
        run->status = 0;
    }
    return shrun_close(run);
}
