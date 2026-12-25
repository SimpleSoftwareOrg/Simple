#include <string.h>

#include "lib/fmt/briefform/src/briefform_internal.h"

static bool is_line(core_str_t text) {
    return text.len > 0 && memchr(text.ptr, '\n', text.len) == NULL;
}

static bool goals_hold(const briefform_parts *parts) {
    if (parts->goal_count == 0 || parts->goal_count > BRIEFFORM_GOALS) return false;
    for (uint32_t place = 0; place < parts->goal_count; place++) {
        if (!is_line(parts->goals[place].words)) return false;
    }
    return true;
}

static briefform_reason judge_paper(const briefform_parts *parts, crewrole_paper wanted) {
    if (wanted != CREWROLE_PAPER_NONE && parts->step == 0) return BRIEFFORM_NO_STEP;
    if (wanted != CREWROLE_PAPER_NONE && parts->paper == CREWROLE_PAPER_NONE) return BRIEFFORM_NO_PAPER;
    return parts->paper == wanted ? BRIEFFORM_OK : BRIEFFORM_OTHER_PAPER;
}

static bool folders_hold(const briefform_parts *parts, crewrole_writes writes) {
    if (parts->folder_count > BRIEFFORM_FOLDERS) return false;
    if (parts->folder_count > 0 && writes != CREWROLE_WRITES_FOLDERS) return false;
    for (uint32_t place = 0; place < parts->folder_count; place++) {
        if (!is_line(parts->folders[place])) return false;
    }
    return true;
}

static bool rule_holds(const briefform_rule *rules, uint32_t place) {
    const briefform_rule *rule = &rules[place];
    if (rule->number == 0 || rule->number > BRIEFFORM_RULE_LAST || !is_line(rule->sentence)) return false;
    for (uint32_t before = 0; before < place; before++) {
        if (rules[before].number == rule->number) return false;
    }
    return true;
}

static bool rules_hold(const briefform_parts *parts) {
    const briefform_design *design = &parts->design;
    if (design->rule_count == 0) return true;
    if (parts->job != CREWROLE_CODER || design->rule_count > BRIEFFORM_RULES || !is_line(design->name)) return false;
    for (uint32_t place = 0; place < design->rule_count; place++) {
        if (!rule_holds(design->rules, place)) return false;
    }
    return true;
}

static bool remark_holds(const briefform_remark *remarks, uint32_t place) {
    if (remarks[place].number == 0 || remarks[place].words.len == 0) return false;
    for (uint32_t before = 0; before < place; before++) {
        if (remarks[before].number == remarks[place].number) return false;
    }
    return true;
}

static bool remarks_hold(const briefform_parts *parts) {
    if (parts->remark_count > BRIEFFORM_REMARKS) return false;
    for (uint32_t place = 0; place < parts->remark_count; place++) {
        if (!remark_holds(parts->remarks, place)) return false;
    }
    return true;
}

briefform_reason briefform_judge(const briefform_parts *parts) {
    const crewrole_row *row = crewrole_at(parts->job);
    if (row == NULL) return BRIEFFORM_NO_JOB;
    if (!goals_hold(parts)) return BRIEFFORM_NO_GOAL;
    if (parts->task.words.len == 0) return BRIEFFORM_NO_TASK;
    if (parts->done_when.words.len == 0) return BRIEFFORM_NO_DONE_WHEN;
    briefform_reason reason = judge_paper(parts, row->paper);
    if (reason != BRIEFFORM_OK) return reason;
    if (!folders_hold(parts, row->writes)) return BRIEFFORM_BAD_FOLDERS;
    if (!rules_hold(parts)) return BRIEFFORM_BAD_RULES;
    return remarks_hold(parts) ? BRIEFFORM_OK : BRIEFFORM_BAD_REMARKS;
}
