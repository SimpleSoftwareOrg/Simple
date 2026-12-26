#include <string.h>

#include "tools/design/check/src/designcheck_internal.h"

enum { ROW_IN = 1u << DESIGNFIT_IN, ROW_OUT = 1u << DESIGNFIT_OUT, ROW_RECORDED = 1u << DESIGNFIT_RECORDED };

static const uint32_t rule_ways[] = {
    [DESIGNFIT_NO_SENDER] = ROW_IN,
    [DESIGNFIT_NO_RECEIVER] = ROW_OUT,
    [DESIGNFIT_NO_CHILD_TAKES] = ROW_IN,
    [DESIGNFIT_NO_CHILD_SENDS] = ROW_OUT | ROW_RECORDED,
    [DESIGNFIT_OTHER_LAYOUT] = ROW_IN | ROW_OUT | ROW_RECORDED,
    [DESIGNFIT_SECOND_SENDER] = ROW_OUT | ROW_RECORDED,
    [DESIGNFIT_RING] = 0u,
};

static bool goes(const designcheck_line_ref *row, uint32_t ways) {
    return (ways & (1u << row->way)) != 0u;
}

static bool has_row(const designcheck_state *state, uint32_t part, uint32_t event, uint32_t ways) {
    for (uint32_t index = 0; index < state->line_count; index++) {
        const designcheck_line_ref *row = &state->line_refs[index];
        if (row->part == part && row->event == event && goes(row, ways)) return true;
    }
    return false;
}

static bool child_sends(const designcheck_state *state, const designcheck_line_ref *row) {
    for (uint32_t index = 0; index < state->line_count; index++) {
        const designcheck_line_ref *child = &state->line_refs[index];
        if (child->event != row->event || state->parts[child->part].parent != row->part) continue;
        if (goes(child, ROW_RECORDED) || (goes(child, ROW_OUT) && child->partner == row->part)) return true;
    }
    return false;
}

static bool breaks_layout(const designcheck_state *state, const designcheck_line_ref *row, uint32_t other) {
    bool above = other == state->parts[row->part].parent;
    if (goes(row, ROW_RECORDED)) return above && has_row(state, other, row->event, ROW_RECORDED);
    if (row->partner != other) return false;
    if (goes(row, ROW_IN)) return !above || has_row(state, other, row->event, ROW_IN);
    return above && has_row(state, other, row->event, ROW_OUT | ROW_RECORDED);
}

static bool breaks_rule(const designcheck_state *state, const designfit_finding *finding, const designcheck_line_ref *row) {
    if (finding->rule == DESIGNFIT_SECOND_SENDER) return true;
    if (finding->rule == DESIGNFIT_OTHER_LAYOUT) return breaks_layout(state, row, finding->other);
    if (row->partner != finding->other) return false;
    return finding->rule != DESIGNFIT_NO_CHILD_SENDS || goes(row, ROW_OUT) || !child_sends(state, row);
}

const designcheck_line_ref *designcheck_find_row(const designcheck_state *state, const designfit_finding *finding, uint32_t before) {
    uint32_t ways = finding->rule <= DESIGNFIT_RING ? rule_ways[finding->rule] : 0u;
    for (uint32_t index = 0; index < state->line_count; index++) {
        const designcheck_line_ref *row = &state->line_refs[index];
        if (row->merged || row->part != finding->part || row->event != finding->event || !goes(row, ways)) continue;
        if (!breaks_rule(state, finding, row)) continue;
        if (before == 0u) return row;
        before--;
    }
    return NULL;
}

static bool reach_more(designcheck_state *state, uint32_t first) {
    bool grown = false;
    bool *reached = state->scratch.reached;
    for (uint32_t index = 0; index < state->give_count; index++) {
        const designcheck_give_ref *give = &state->give_refs[index];
        if (!reached[give->on_event] || reached[give->out_event] || give->out_event < first) continue;
        if (state->parts[give->part].outside || !state->last_level[give->part]) continue;
        reached[give->out_event] = true;
        grown = true;
    }
    return grown;
}

static uint32_t find_ring_line(designcheck_state *state, const designfit_finding *finding) {
    memset(state->scratch.reached, 0, sizeof state->scratch.reached);
    state->scratch.reached[finding->event] = true;
    while (reach_more(state, finding->event)) {}
    for (uint32_t index = 0; index < state->give_count; index++) {
        const designcheck_give_ref *give = &state->give_refs[index];
        if (give->part != finding->part || give->out_event != finding->event) continue;
        if (state->scratch.reached[give->on_event]) return give->line;
    }
    return state->files[state->part_files[finding->part]].name_line;
}

static designcheck_place find_circle_place(const designcheck_state *state, uint32_t part) {
    const designcheck_file_info *info = &state->files[state->part_files[part]];
    designcheck_place place = {info->filename, info->name_line};
    uint32_t above = part;
    for (uint32_t steps = 0; steps < state->part_count && above != DESIGNFIT_NONE; steps++) {
        uint32_t index = state->parent_refs[above];
        if (index != DESIGNFIT_NONE) {
            const designcheck_child_ref *ref = &state->child_refs[index];
            place = (designcheck_place){state->files[state->part_files[ref->part]].filename, ref->line};
        }
        above = state->parts[above].parent;
        if (above == part) break;
    }
    return place;
}

designcheck_place designcheck_place_of(designcheck_state *state, const designfit_finding *finding, const designcheck_line_ref *row) {
    const designcheck_file_info *info = &state->files[state->part_files[finding->part]];
    if (finding->rule == DESIGNFIT_OWN_ANCESTOR) return find_circle_place(state, finding->part);
    uint32_t line = info->name_line;
    if (row != NULL) line = row->file_line;
    else if (finding->rule == DESIGNFIT_RING) line = find_ring_line(state, finding);
    else if (finding->rule == DESIGNFIT_LAST_WITH_CHILDREN) line = info->module_line;
    else if (finding->rule == DESIGNFIT_UPPER_OUTSIDE) line = info->outside_line;
    return (designcheck_place){info->filename, line};
}
