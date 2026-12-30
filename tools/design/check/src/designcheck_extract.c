#include "tools/design/check/src/designcheck_internal.h"

static bool load_meta_line(designcheck_file_info *info, const designform_line *line) {
    if (line->word == DESIGNFORM_NAME) {
        info->name = line->name;
        info->name_line = line->number;
    } else if (line->word == DESIGNFORM_GOAL) {
        info->goal = line->text;
    } else if (line->word == DESIGNFORM_ONE_PERSON) {
        info->one_answer = line->answer;
        info->one_reason = line->text;
        info->one_line = line->number;
    } else if (line->word == DESIGNFORM_RISK) {
        info->risk = line->risk;
        info->risk_line = line->number;
    } else {
        return false;
    }
    return true;
}

static void load_flag_line(designcheck_file_info *info, const designform_line *line) {
    if (line->word == DESIGNFORM_MODULE) {
        info->has_module = 1u;
        info->module_line = line->number;
    } else if (line->word == DESIGNFORM_OUTSIDE) {
        info->outside = 1u;
        if (info->outside_line == 0u) info->outside_line = line->number;
    } else if (line->word == DESIGNFORM_SCREEN) {
        info->screen = 1u;
    } else if (line->word == DESIGNFORM_SKELETON) {
        info->skeleton = 1u;
    } else if (line->word == DESIGNFORM_RELEASE && info->release_count < DESIGNCHECK_RELEASE_LINES) {
        info->release_lines[info->release_count] = line->number;
        info->release_text[info->release_count] = line->text;
        info->release_count++;
    }
}

static bool add_draft(designcheck_state *state, uint32_t part, const designform_line *line) {
    uint32_t event_id = 0;
    if (!designcheck_intern_event(state, line->name, &event_id)) return false;
    if (!designcheck_has_room(state, DESIGNCHECK_TABLE_DRAFTS, state->draft_count)) return false;
    uint64_t layout = designcheck_layout_hash(state, line->text);
    core_str_t rest = line->text;
    core_str_t fname;
    core_str_t ftype;
    while (rest.len > 0u && designform_field(&rest, &fname, &ftype)) {
        uint32_t field_id = 0;
        if (!designcheck_intern_field(state, fname, &field_id)) return false;
        if (!designcheck_add_event_field(state, event_id, field_id)) return false;
    }
    state->drafts[state->draft_count++] = (designcheck_draft_info){part, event_id, line->number, layout};
    return true;
}

static bool add_io_line(designcheck_state *state, uint32_t part, const designform_line *line) {
    uint32_t event_id = 0;
    if (!designcheck_intern_event(state, line->name, &event_id)) return false;
    if (!designcheck_has_room(state, DESIGNCHECK_TABLE_LINES, state->line_count)) return false;
    uint8_t way = (uint8_t)DESIGNFIT_IN;
    if (line->word == DESIGNFORM_OUT) way = line->other.len == 0u ? (uint8_t)DESIGNFIT_RECORDED : (uint8_t)DESIGNFIT_OUT;
    state->line_refs[state->line_count++] = (designcheck_line_ref){
        .part = part,
        .event = event_id,
        .partner = DESIGNFIT_NONE,
        .file_line = line->number,
        .partner_name = line->other,
        .way = way,
    };
    return true;
}

static bool add_on_lines(designcheck_state *state, uint32_t part, const designform_line *line) {
    uint32_t on_id = 0;
    if (!designcheck_intern_event(state, line->name, &on_id)) return false;
    core_str_t rest = line->text;
    core_str_t target;
    while (rest.len > 0u && designform_listed(&rest, &target)) {
        uint32_t out_id = 0;
        if (!designcheck_intern_event(state, target, &out_id)) return false;
        if (!designcheck_has_room(state, DESIGNCHECK_TABLE_GIVES, state->give_count)) return false;
        state->give_refs[state->give_count++] = (designcheck_give_ref){part, on_id, out_id, line->number};
    }
    return true;
}

static bool add_child_ref(designcheck_state *state, uint32_t part, const designform_line *line) {
    if (!designcheck_has_room(state, DESIGNCHECK_TABLE_CHILDREN, state->child_count)) return false;
    state->child_refs[state->child_count++] = (designcheck_child_ref){part, line->number, line->name};
    return true;
}

bool designcheck_extract_meta(designcheck_file_info *info, const designform_line *line) {
    if (load_meta_line(info, line)) return true;
    load_flag_line(info, line);
    return true;
}

bool designcheck_add_rule(designcheck_state *state, uint32_t file_index, const designform_line *line) {
    if (!designcheck_has_room(state, DESIGNCHECK_TABLE_RULES, state->rule_count)) return false;
    uint32_t slot = state->rule_count;
    state->rules[slot] = (designcheck_rule_info){
        .rule_id = slot + 1u,
        .file_index = file_index,
        .line = line->number,
        .code = line->name,
        .text = line->text,
    };
    state->rule_ids[slot] = slot + 1u;
    state->rule_count++;
    return true;
}

bool designcheck_handle_design_line(designcheck_state *state, uint32_t part, const designform_line *line) {
    if (line->word == DESIGNFORM_IN || line->word == DESIGNFORM_OUT) return add_io_line(state, part, line);
    if (line->word == DESIGNFORM_ON) return add_on_lines(state, part, line);
    if (line->word == DESIGNFORM_EVENT) return add_draft(state, part, line);
    if (line->word == DESIGNFORM_CHILD) return add_child_ref(state, part, line);
    return true;
}
