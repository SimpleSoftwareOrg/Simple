#include "ctest/ctest.h"
#include "lib/fmt/briefform/tests/briefform_kit.h"

enum { MANY = BRIEFFORM_RULES + 1 };

static const crewrole_job g_with_paper[] = {CREWROLE_ANALYST, CREWROLE_DESIGNER, CREWROLE_CRITIC, CREWROLE_READER, CREWROLE_INVESTIGATOR};
static const crewrole_job g_without_paper[] = {CREWROLE_CODER, CREWROLE_CLERK, CREWROLE_LEAD, CREWROLE_ANSWERER};
static briefform_parts parts;
static briefform_text goals[MANY];
static core_str_t folders[MANY];
static briefform_rule rules[MANY];
static char room[BRIEFFORM_ROOM];

static void gives(ctest_t *test, briefform_reason reason) {
    briefform_brief brief = briefform_write(&parts, room);
    CHECK_EQ_U64(test, brief.reason, reason);
    CHECK_EQ_U64(test, brief.left_out, 0);
    CHECK(test, (brief.text.len > 0) == (reason == BRIEFFORM_OK));
    CHECK(test, (brief.same_bytes > 0) == (reason == BRIEFFORM_OK));
}

static void has(ctest_t *test, const char *piece, uint32_t times) {
    CHECK_EQ_U64(test, briefform_kit_count(briefform_write(&parts, room).text, piece), times);
}

static void coder_with_many(void) {
    briefform_kit_sample(&parts, CREWROLE_CODER);
    for (uint32_t place = 0; place < MANY; place++) {
        goals[place] = briefform_kit_own("a goal");
        folders[place] = core_str_from_cstr("lib/a");
        rules[place] = (briefform_rule){core_str_from_cstr("a rule"), place + 1u};
    }
    parts.goals = goals;
    parts.folders = folders;
    parts.design.rules = rules;
}

static void t_no_goal_no_brief(ctest_t *test) {
    coder_with_many();
    parts.goal_count = 0;
    gives(test, BRIEFFORM_NO_GOAL);
    parts.goal_count = BRIEFFORM_GOALS;
    gives(test, BRIEFFORM_OK);
    parts.goal_count = BRIEFFORM_GOALS + 1;
    gives(test, BRIEFFORM_NO_GOAL);
    parts.goal_count = 2;
    goals[1] = briefform_kit_own("a\nb");
    gives(test, BRIEFFORM_NO_GOAL);
    goals[1] = briefform_kit_own("b");
    goals[0] = briefform_kit_own("");
    gives(test, BRIEFFORM_NO_GOAL);
}

static void t_no_task_and_no_done_when(ctest_t *test) {
    briefform_kit_sample(&parts, CREWROLE_CODER);
    parts.task = briefform_kit_own("");
    gives(test, BRIEFFORM_NO_TASK);
    briefform_kit_sample(&parts, CREWROLE_CODER);
    parts.done_when = briefform_kit_own("");
    gives(test, BRIEFFORM_NO_DONE_WHEN);
}

static void t_the_brief_names_tool_step_and_kind(ctest_t *test) {
    static const char *const facts[] = {"The number of the step is 4812, the kind of paper is analysis.",
                                        "The number of the step is 4812, the kind of paper is design.",
                                        "The number of the step is 4812, the kind of paper is findings.",
                                        "The number of the step is 4812, the kind of paper is findings.",
                                        "The number of the step is 4812, the kind of paper is report."};
    static const char *const commands[] = {"\nfactory call paper_add kind=analysis name=analysis.txt --file analysis.txt\n",
                                           "\nfactory call paper_add kind=design name=design.txt --file design.txt\n",
                                           "\nfactory call paper_add kind=findings name=findings.txt --file findings.txt\n",
                                           "\nfactory call paper_add kind=findings name=findings.txt --file findings.txt\n",
                                           "\nfactory call paper_add kind=report name=report.txt --file report.txt\n"};
    for (uint32_t place = 0; place < 5; place++) {
        briefform_kit_sample(&parts, g_with_paper[place]);
        has(test, facts[place], 1);
        has(test, commands[place], 1);
        has(test, "\nDone without this paper counts as a fault of the work.\n", 1);
    }
    for (uint32_t place = 0; place < 4; place++) {
        briefform_kit_sample(&parts, g_without_paper[place]);
        gives(test, BRIEFFORM_OK);
        has(test, "paper_add", 0);
    }
}

static void t_without_the_number_of_the_step_no_brief(ctest_t *test) {
    for (uint32_t place = 0; place < 5; place++) {
        briefform_kit_sample(&parts, g_with_paper[place]);
        parts.step = 0;
        gives(test, BRIEFFORM_NO_STEP);
        parts.step = 1;
        parts.paper = CREWROLE_PAPER_NONE;
        gives(test, BRIEFFORM_NO_PAPER);
        parts.paper = CREWROLE_PAPER_MOCKUP;
        gives(test, BRIEFFORM_OTHER_PAPER);
    }
    briefform_kit_sample(&parts, CREWROLE_CODER);
    parts.paper = CREWROLE_PAPER_DESIGN;
    gives(test, BRIEFFORM_OTHER_PAPER);
}

static void t_a_design_with_rules_puts_the_duty_into_the_brief(ctest_t *test) {
    briefform_kit_sample(&parts, CREWROLE_CODER);
    has(test, "\nrule R1 ", 1);
    has(test, "\nrule R7 ", 1);
    has(test, "rulerows add", 1);
    has(test, "lib/sim/apprules", 1);
    has(test, "lib/fmt/reldecl", 1);
    has(test, "The design door.entry has 2 rules.", 1);
    parts.design.rule_count = 1;
    parts.design.makes_rows = false;
    parts.design.seen_by_others = false;
    has(test, "has 1 rule.", 1);
    has(test, "rulerows", 0);
    has(test, "reldecl", 0);
    parts.design.rule_count = 0;
    gives(test, BRIEFFORM_OK);
    has(test, "# Rules of the design", 0);
}

static void one_wrong_rule(ctest_t *test, const char *sentence, uint32_t number) {
    coder_with_many();
    rules[1] = (briefform_rule){core_str_from_cstr(sentence), number};
    gives(test, BRIEFFORM_BAD_RULES);
}

static void t_wrong_rules_are_refused(ctest_t *test) {
    one_wrong_rule(test, "a rule", 1);
    one_wrong_rule(test, "a rule", 0);
    one_wrong_rule(test, "a rule", BRIEFFORM_RULE_LAST + 1);
    one_wrong_rule(test, "", 2);
    one_wrong_rule(test, "a\nb", 2);
    coder_with_many();
    parts.design.rule_count = MANY;
    gives(test, BRIEFFORM_BAD_RULES);
    parts.design.rule_count = BRIEFFORM_RULES;
    rules[BRIEFFORM_RULES - 1].number = BRIEFFORM_RULE_LAST;
    gives(test, BRIEFFORM_OK);
    has(test, "\nrule R", BRIEFFORM_RULES);
    parts.design.name = core_str_from_cstr("");
    gives(test, BRIEFFORM_BAD_RULES);
    parts.design.name = core_str_from_cstr("a\nb");
    gives(test, BRIEFFORM_BAD_RULES);
    briefform_kit_sample(&parts, CREWROLE_READER);
    parts.design = (briefform_design){.name = core_str_from_cstr("a"), .rules = rules, .rule_count = 1};
    gives(test, BRIEFFORM_BAD_RULES);
}

static void t_wrong_folders_are_refused(ctest_t *test) {
    coder_with_many();
    parts.folder_count = BRIEFFORM_FOLDERS;
    gives(test, BRIEFFORM_OK);
    parts.folder_count = BRIEFFORM_FOLDERS + 1;
    gives(test, BRIEFFORM_BAD_FOLDERS);
    parts.folder_count = 2;
    folders[1] = core_str_from_cstr("");
    gives(test, BRIEFFORM_BAD_FOLDERS);
    folders[1] = core_str_from_cstr("a\nb");
    gives(test, BRIEFFORM_BAD_FOLDERS);
    parts.folder_count = 0;
    has(test, "\n# Folders you may change\nNone.\n", 1);
    briefform_kit_sample(&parts, CREWROLE_CRITIC);
    parts.folders = folders;
    parts.folder_count = 1;
    gives(test, BRIEFFORM_BAD_FOLDERS);
}

static void t_a_designer_draws_pages(ctest_t *test) {
    static const crewrole_screen screens[] = {CREWROLE_SCREEN_UNKNOWN, CREWROLE_SCREEN_SHOWN, CREWROLE_SCREEN_NONE};
    briefform_kit_sample(&parts, CREWROLE_DESIGNER);
    for (uint32_t place = 0; place < 3; place++) {
        parts.screen = screens[place];
        has(test, "`mockup --hand-in PAGES`", place < 2 ? 1 : 0);
        has(test, "one person yes", 1);
    }
}

static void t_no_job(ctest_t *test) {
    briefform_kit_sample(&parts, CREWROLE_CODER);
    parts.job = (crewrole_job)0;
    gives(test, BRIEFFORM_NO_JOB);
    parts.job = (crewrole_job)(CREWROLE_JOBS + 1);
    gives(test, BRIEFFORM_NO_JOB);
}

CTEST_SUITE("briefform_rules",
            {"no_goal_no_brief", t_no_goal_no_brief},
            {"no_task_and_no_done_when", t_no_task_and_no_done_when},
            {"the_brief_names_tool_step_and_kind", t_the_brief_names_tool_step_and_kind},
            {"without_the_number_of_the_step_no_brief", t_without_the_number_of_the_step_no_brief},
            {"a_design_with_rules_puts_the_duty_into_the_brief", t_a_design_with_rules_puts_the_duty_into_the_brief},
            {"wrong_rules_are_refused", t_wrong_rules_are_refused},
            {"wrong_folders_are_refused", t_wrong_folders_are_refused},
            {"a_designer_draws_pages", t_a_designer_draws_pages},
            {"no_job", t_no_job})
