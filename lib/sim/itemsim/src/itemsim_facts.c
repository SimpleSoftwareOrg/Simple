#include "lib/sim/itemsim/src/itemsim_internal.h"

static const itemsim_fact_spec fact_specs[] = {
    {ITEMSIM_FACT_ITEM_ASKED, "item.asked", "item,origin,sight,words,asked_us", "item_intake", "itembook"},
    {ITEMSIM_FACT_ITEM_OPENED, "item.opened", "item,parent,points_back,cause,kind,origin,sight,table,one_person", "item_intake", "itembook"},
    {ITEMSIM_FACT_ITEM_REFUSED, "item.refused", "item,cause,reason", "item_intake", "notices"},
    {ITEMSIM_FACT_ITEM_FOUND, "item.found", "item,cause,proof,origin", "explorer", "item_intake"},
    {ITEMSIM_FACT_ITEM_COUNTED, "item.counted", "item,report_kind(counted|waits_outside|note),cause", "item_intake", "itembook"},
    {ITEMSIM_FACT_ITEM_HELD, "item.held", "item,cause,held_from_minute,duration_minutes", "gate", "itembook"},
    {ITEMSIM_FACT_ITEM_HOLD_ENDED, "item.hold_ended", "item,cause,ended_minute,reason", "gate", "itembook"},
    {ITEMSIM_FACT_ITEM_MOVED, "item.moved", "item,table,stage,from_stage", "item_step", "itembook"},
    {ITEMSIM_FACT_ITEM_RANKED, "item.ranked", "item,person_level,agent_level,place", "item_order", "notices"},
    {ITEMSIM_FACT_ITEM_LIMITED, "item.limited", "item,tokens,money,minutes", "item_step", "itembook"},
    {ITEMSIM_FACT_ITEM_NEEDS, "item.needs", "item,other,why,waits", "item_step", "itembook"},
    {ITEMSIM_FACT_ITEM_FOLDERS, "item.folders", "item,folder_slot,kind(reserved|expected)", "item_step", "folderhold"},
    {ITEMSIM_FACT_ITEM_STEP_WANTED, "item.step_wanted", "item,step,role,place,stage", "item_step", "agents"},
    {ITEMSIM_FACT_ITEM_STEP_STILL, "item.step_still", "item,step,minute", "agents", "item_step"},
    {ITEMSIM_FACT_ITEM_STEP_ENDED, "item.step_ended", "item,step,role,place,answer,tokens,seconds,costs", "item_bridge", "itembook"},
    {ITEMSIM_FACT_ITEM_STEP_STOPPED, "item.step_stopped", "item,step,reason", "item_step", "agents"},
    {ITEMSIM_FACT_ITEM_UNDONE, "item.undone", "item,from_stage,to_stage,reason", "release", "item_step"},
    {ITEMSIM_FACT_ITEM_CLOSED, "item.closed", "item,other,how,version,time_ms,seen_outside", "item_step", "itembook"},
    {ITEMSIM_FACT_ASK_WANTED, "ask.wanted", "ask,item,kind,person,undo,paper", "item_step", "ask_keep"},
    {ITEMSIM_FACT_ASK_OPENED, "ask.opened", "ask,item,kind,person,undo,place,reach,one_person", "ask_keep", "notices"},
    {ITEMSIM_FACT_ASK_ANSWERED, "ask.answered", "ask,person,owner,team,seen,answer,choice", "ui_action", "askbook"},
    {ITEMSIM_FACT_ASK_OVERRULED, "ask.overruled", "ask,person,owner,seen,answer,choice", "ui_action", "askbook"},
    {ITEMSIM_FACT_ASK_REPLIED, "ask.replied", "ask,person,minute", "ui_action", "askbook"},
    {ITEMSIM_FACT_ASK_SETTLED, "ask.settled", "ask,item,how,answer,grant,decision_paper", "askbook", "item_step"},
    {ITEMSIM_FACT_ASK_DECIDED, "ask.decided", "ask,item,decision_paper_hash,reason,other_choices,way_back", "agents", "askbook"},
    {ITEMSIM_FACT_ASK_TAKEN_BACK, "ask.taken_back", "ask,person,owner,step_open,minute", "ui_action", "askbook"},
    {ITEMSIM_FACT_ASK_WITHDRAWN, "ask.withdrawn", "ask,asker,reason,minute", "release", "askbook"},
    {ITEMSIM_FACT_ASK_GRANT_GIVEN, "ask.grant_given", "grant,person,kind,over,until_s,times", "access", "askbook"},
    {ITEMSIM_FACT_ASK_GRANT_ENDED, "ask.grant_ended", "grant,person,owner,reason", "access", "askbook"},
    {ITEMSIM_FACT_PAPER_ADDED, "paper.added", "paper,item,kind,hash,length", "paper_tool", "item_papers"},
    {ITEMSIM_FACT_PAPER_CHECKED, "paper.checked", "paper,item,has_report,rules_count,checked_count,reasoned_count", "program_step", "item_papers"},
    {ITEMSIM_FACT_PAPER_SEEN, "paper.seen", "paper,item,person,minute", "paper_tool", "item_papers"},
    {ITEMSIM_FACT_PAPER_MARKED, "paper.marked", "paper,item,page,part,position,screen_size,theme,remark", "paper_tool", "item_papers"},
    {ITEMSIM_FACT_PAPER_REVIEW_WANTED, "paper.review_wanted", "paper,item,class,author,modules", "item_step", "readers"},
    {ITEMSIM_FACT_RELEASE_ORDERED, "release.ordered", "item,paper,person,one_person,on_copy", "release", "item_bridge"},
    {ITEMSIM_FACT_RELEASE_STOPPED, "release.stopped", "item,paper,reason", "release", "item_bridge"},
    {ITEMSIM_FACT_RELEASE_ENDED, "release.ended", "item,paper,reach,minute", "release", "item_bridge"},
    {ITEMSIM_FACT_LANDING_OFFERED, "landing.offered", "item,paper,minute", "landing", "item_bridge"},
    {ITEMSIM_FACT_LANDING_LANDED, "landing.landed", "item,paper,version,minute", "landing", "item_bridge"},
    {ITEMSIM_FACT_LANDING_LEFT, "landing.left", "item,paper,reason,minute", "landing", "item_bridge"},
    {ITEMSIM_FACT_FAULT_CLOSED, "fault.closed", "item,cause,guard_paper,minute", "gate", "item_bridge"},
};

static bool has_text(const char *text) {
    return text != 0 && text[0] != '\0';
}

const itemsim_fact_spec *itemsim_fact_specs(void) {
    return fact_specs;
}

size_t itemsim_fact_count(void) {
    return sizeof fact_specs / sizeof fact_specs[0];
}

const itemsim_fact_spec *itemsim_fact_spec_of(itemsim_fact_kind kind) {
    size_t total = itemsim_fact_count();
    for (size_t index = 0; index < total; index++) {
        if (fact_specs[index].kind == kind) return &fact_specs[index];
    }
    return 0;
}

itemsim_error itemsim_check_facts(const itemsim_fact_spec *specs, size_t count) {
    if (specs == 0 || count == 0) return ITEMSIM_E_BAD_FACT;
    for (size_t index = 0; index < count; index++) {
        if (!has_text(specs[index].name) || !has_text(specs[index].fields)) return ITEMSIM_E_BAD_FACT;
        if (!has_text(specs[index].sender)) return ITEMSIM_E_NO_SENDER;
        if (!has_text(specs[index].reader)) return ITEMSIM_E_NO_READER;
    }
    return ITEMSIM_OK;
}
