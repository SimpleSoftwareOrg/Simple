#include "lib/fmt/briefform/src/briefform_internal.h"

static void put_waiting(core_buf_t *into, uint32_t waiting) {
    if (waiting == 0) return;
    core_buf_put_u64(into, waiting);
    briefform_put_word(into, waiting == 1 ? " more waits" : " more wait");
    briefform_put_word(into, " for the next step: there was no room for it here.\n");
}

void briefform_put_remarks(core_buf_t *into, const briefform_parts *parts, uint32_t given) {
    if (parts->remark_count == 0) return;
    briefform_put_heading(into, "Remarks of people");
    briefform_put_word(into, briefform_fixed.remarks);
    for (uint32_t place = 0; place < given; place++) {
        briefform_put_word(into, "Remark ");
        core_buf_put_u64(into, parts->remarks[place].number);
        briefform_put_word(into, ":\n");
        briefform_put_frame(into, parts->remarks[place].words);
    }
    put_waiting(into, parts->remark_count - given);
}

static void put_rule_lines(core_buf_t *into, const briefform_design *design) {
    for (uint32_t place = 0; place < design->rule_count; place++) {
        briefform_put_word(into, "rule R");
        core_buf_put_u64(into, design->rules[place].number);
        core_buf_put_char(into, ' ');
        briefform_put_own(into, design->rules[place].sentence);
    }
}

void briefform_put_rules(core_buf_t *into, const briefform_design *design) {
    if (design->rule_count == 0) return;
    briefform_put_heading(into, "Rules of the design");
    briefform_put_word(into, "The design ");
    core_buf_put_str(into, design->name);
    briefform_put_word(into, " has ");
    core_buf_put_u64(into, design->rule_count);
    briefform_put_word(into, design->rule_count == 1 ? " rule." : " rules.");
    briefform_put_word(into, briefform_duties.begin);
    put_rule_lines(into, design);
    if (design->makes_rows) briefform_put_word(into, briefform_duties.add_rows);
    briefform_put_word(into, briefform_duties.each);
    if (design->seen_by_others) briefform_put_word(into, briefform_duties.declare);
}

static void put_paper(core_buf_t *into, uint64_t step, const char *kind) {
    briefform_put_word(into, "Hand it in as a paper with the tool paper_add. The number of the step is ");
    core_buf_put_u64(into, step);
    briefform_put_word(into, ", the kind of paper is ");
    briefform_put_word(into, kind);
    briefform_put_word(into, ". Type this whole command:\nfactory call paper_add kind=");
    briefform_put_word(into, kind);
    briefform_put_word(into, " name=");
    briefform_put_word(into, kind);
    briefform_put_word(into, ".txt --file ");
    briefform_put_word(into, kind);
    briefform_put_word(into, ".txt\n");
    briefform_put_word(into, briefform_fixed.paper_fault);
}

void briefform_put_form(core_buf_t *into, const briefform_parts *parts) {
    bool designer = parts->job == CREWROLE_DESIGNER;
    briefform_put_heading(into, "Form of the result");
    briefform_put_word(into, briefform_job_at(parts->job)->form);
    core_buf_put_char(into, '\n');
    if (designer) briefform_put_word(into, briefform_fixed.one_person);
    if (parts->paper != CREWROLE_PAPER_NONE) put_paper(into, parts->step, briefform_kind_word(parts->paper));
    if (designer && parts->screen != CREWROLE_SCREEN_NONE) briefform_put_word(into, briefform_fixed.screen);
}
