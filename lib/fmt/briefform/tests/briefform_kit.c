#include "lib/fmt/briefform/tests/briefform_kit.h"

#include <string.h>

#include "lib/fmt/briefform/briefform_kept.h"

#define TEXT(words) {words, sizeof(words) - 1u}

static const briefform_text g_goals[] = {
    {TEXT("The door lets each ticket in once."), false},
    {TEXT("Guests get in fast."), false},
    {TEXT("The evening earns money."), false},
};
static const core_str_t g_folders[] = {TEXT("systems/door/entry"), TEXT("systems/door/list")};
static const briefform_rule g_rules[] = {
    {TEXT("A ticket goes in once."), 1},
    {TEXT("An unknown ticket is refused."), 7},
};
static const char *const g_names[CREWROLE_JOBS + 1] = {
    "", "analyst", "designer", "critic", "coder", "reader", "investigator", "clerk", "lead", "answerer",
};

briefform_text briefform_kit_own(const char *words) {
    return (briefform_text){core_str_from_cstr(words), false};
}

briefform_text briefform_kit_outside(const char *words) {
    return (briefform_text){core_str_from_cstr(words), true};
}

briefform_text briefform_kit_long(size_t bytes) {
    static char room[BRIEFFORM_KIT_LONG];
    memset(room, 'x', sizeof room);
    return (briefform_text){{room, bytes}, false};
}

static void add_history(briefform_parts *into) {
    into->map = briefform_kit_own("lib/ds/slotindex: Finds the slot of a row\n");
    into->decisions = briefform_kit_own("A ticket is never sold twice.\n");
    into->before = briefform_kit_own("The table was too small.\n");
    into->patch = briefform_kit_own("+    TICKETS = 4096\n");
    into->failed = briefform_kit_outside("a_full_table: expected 4096, got 1024");
}

static void add_coder(briefform_parts *into) {
    into->design.name = core_str_from_cstr("door.entry");
    into->design.rules = g_rules;
    into->design.rule_count = 2;
    into->design.makes_rows = true;
    into->design.seen_by_others = true;
}

static void add_job(briefform_parts *into, const crewrole_row *row) {
    into->paper = row->paper;
    if (row->paper != CREWROLE_PAPER_NONE) into->step = BRIEFFORM_KIT_STEP;
    if (row->writes == CREWROLE_WRITES_FOLDERS) {
        into->folders = g_folders;
        into->folder_count = 2;
    }
    if (row->job == CREWROLE_CODER) add_coder(into);
    if (row->job == CREWROLE_DESIGNER) into->screen = CREWROLE_SCREEN_SHOWN;
}

void briefform_kit_sample(briefform_parts *into, crewrole_job job) {
    memset(into, 0, sizeof *into);
    into->job = job;
    into->house = core_str_from_cstr("- Every function has at most 20 lines.\n");
    into->goals = g_goals;
    into->goal_count = 3;
    into->task = briefform_kit_own("Refuse a ticket that is already inside.\nSay why.\n");
    into->done_when = briefform_kit_own("- [ ] `a_ticket_goes_in_once`\n");
    add_history(into);
    const crewrole_row *row = crewrole_at(job);
    if (row != NULL) add_job(into, row);
}

core_str_t briefform_kit_kept(crewrole_job job) {
    core_str_t rest = {(const char *)briefform_kept, briefform_kept_len};
    core_str_t text = {NULL, 0};
    core_str_t name = {NULL, 0};
    while (core_str_split_once(rest, core_str_from_cstr("=== "), NULL, &rest)) {
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &name, &rest);
        (void)core_str_split_once(rest, core_str_from_cstr("=== "), &text, NULL);
        if (core_str_eq(name, core_str_from_cstr(g_names[job]))) return text;
    }
    return (core_str_t){NULL, 0};
}

uint32_t briefform_kit_count(core_str_t text, const char *piece) {
    uint32_t count = 0;
    while (core_str_split_once(text, core_str_from_cstr(piece), NULL, &text)) count++;
    return count;
}
