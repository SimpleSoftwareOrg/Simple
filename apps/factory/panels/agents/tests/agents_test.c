#include "apps/factory/panels/agents/agents.h"

#include <string.h>

#include "apps/factory/panels/panel/tests/panel_kit.h"
#include "ctest/ctest.h"

enum { AGENTS_LIMIT = AGENTS_PARTS + 1, AGENTS_COPY = 4096 };

static agents_facts agents_sample;
static const char agents_open[] = "{\"event\":{\"name\":\"agents.open\",\"context\":{\"row\":{\"@path\":\"id\"}}}}";
static char agents_rows_copy[AGENTS_COPY];
static char agents_long_text[PANEL_WORDS_MOST + 1];
static char agents_long_proj[PANEL_PROJECT_MOST + 1];
static uint32_t agents_drawn;

static core_str_t agents_str(const char *words) {
    return core_str_from_cstr(words);
}

static uint32_t agents_wrap(panels_pen *pen, const void *facts) {
    agents_drawn = agents_draw(pen, facts);
    return agents_drawn;
}

static bool agents_shows(void) {
    const panel_kit_panel panel = {.name = "agents", .draw = agents_wrap, .parts_max = AGENTS_LIMIT};
    return panel_kit_draws(&panel, &agents_sample);
}

static void agents_reset(uint32_t count, uint32_t total, uint32_t still) {
    memset(&agents_sample, 0, sizeof agents_sample);
    agents_sample.head = panel_kit_head();
    agents_sample.head.total = total;
    agents_sample.count = count;
    agents_sample.still = still;
}

static void agents_set_row(uint32_t index, uint64_t key, const char *proj_name, const char *title) {
    panel_agent *agent = &agents_sample.rows[index];
    agent->key = key;
    agent->since_s = agents_sample.head.now_s - 7200;
    agent->state = PANEL_IS_AT_WORK;
    panel_words_set(&agent->title, agents_str(title));
    if (proj_name != NULL) (void)panel_project_set(&agent->project, index + 7, agents_str(proj_name));
}

static void agents_fill_max(void) {
    memset(agents_long_text, 'T', PANEL_WORDS_MOST);
    agents_long_text[PANEL_WORDS_MOST] = '\0';
    memset(agents_long_proj, 'P', PANEL_PROJECT_MOST);
    agents_long_proj[PANEL_PROJECT_MOST] = '\0';
    agents_reset(PANEL_LIST_MOST, PANEL_LIST_MOST, 12);
    agents_sample.head.now_s = UINT64_MAX;
    agents_sample.head.heard_s = UINT64_MAX - 180;
    for (uint32_t index = 0; index < PANEL_LIST_MOST; index++) {
        panel_agent *agent = &agents_sample.rows[index];
        agents_set_row(index, 300 + index, agents_long_proj, agents_long_text);
        agent->since_s = 1;
        agent->still_since_s = 1;
        agent->step = UINT32_MAX;
        agent->steps = UINT32_MAX;
        panel_words_set(&agent->doing, agents_str(agents_long_text));
    }
}

static void t_agents_judge(ctest_t *test) {
    const panel_kit_panel panel = {.name = "agents", .draw = agents_draw, .facts = &agents_sample,
                                   .facts_bytes = sizeof agents_sample, .parts_max = AGENTS_LIMIT};
    agents_reset(1, 1, 0);
    agents_set_row(0, 42, "Quince", "Fix parser");
    CHECK_EQ_I64(test, panel_kit_judge(&panel), PANEL_KIT_FINE);
}

static void t_agents_none_one_most(ctest_t *test) {
    const char *rows;
    agents_reset(0, 0, 0);
    CHECK(test, agents_shows());
    CHECK_EQ_U64(test, agents_drawn, 1 + PARTS_HEAD);
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_Body", "children"), "[\"agentsC_head\"]");
    agents_reset(1, 1, 0);
    agents_set_row(0, 10, "Quince", "One task");
    CHECK(test, agents_shows());
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_more", "text"), "\"\"");
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_still", "text"), "none");
    agents_fill_max();
    CHECK(test, agents_shows());
    CHECK(test, agents_drawn <= AGENTS_PARTS);
    rows = panel_kit_data("/agentsC/rows");
    CHECK(test, strstr(rows, agents_long_proj) != NULL);
    CHECK(test, strstr(rows, "213503982334601 days") != NULL);
    agents_sample.head.total = 1000000;
    CHECK(test, agents_shows());
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_more", "text"), "\"999988 more\"");
}

static void agents_prepare_three(void) {
    agents_reset(3, 5, 2);
    agents_sample.head.scope = PANEL_SCOPE_EVERY;
    agents_sample.head.project = (panel_project){0};
    agents_set_row(0, 1, "Quince", "Build");
    panel_words_set(&agents_sample.rows[0].doing, agents_str("running tests"));
    agents_sample.rows[0].step = 4;
    agents_sample.rows[0].steps = 8;
    agents_sample.rows[0].still_since_s = agents_sample.head.now_s - 720;
    agents_set_row(1, 2, "Medlar", "Check");
    agents_sample.rows[1].since_s = 0;
    agents_sample.rows[1].step = 0;
    agents_sample.rows[1].steps = 8;
    agents_set_row(2, 3, NULL, "Clean");
    agents_sample.rows[2].since_s = agents_sample.head.now_s - 10800;
    agents_sample.rows[2].step = 4;
    agents_sample.rows[2].steps = 0;
}

static void t_agents_second_line_and_still(ctest_t *test) {
    const char *rows;
    agents_prepare_three();
    CHECK(test, agents_shows());
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_still", "text"), "\"2 of them stand still\"");
    rows = panel_kit_data("/agentsC/rows");
    CHECK(test, strstr(rows, "Quince, running tests, step 4 of 8, nothing moves for 12 min") != NULL);
    CHECK(test, strstr(rows, "2 h") == NULL);
    CHECK(test, strstr(rows, "Medlar\"") != NULL);
    CHECK(test, strstr(rows, "step 0 of 8") == NULL);
    CHECK(test, strstr(rows, "step 4 of 0") == NULL);
    CHECK(test, strstr(rows, "no project, for 3 h") != NULL);
    agents_sample.still = 1;
    CHECK(test, agents_shows());
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_still", "text"), "\"1 of them stands still\"");
}

static void t_agents_still_line_has_its_place(ctest_t *test) {
    agents_prepare_three();
    agents_sample.still = 4;
    CHECK(test, agents_shows());
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_still", "text"), "\"4 of them stand still\"");
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_Body", "children"),
                 "[\"agentsC_head\",\"agentsC_still\",\"agentsC_rows\",\"agentsC_more\"]");
    agents_reset(0, 5, 5);
    CHECK(test, agents_shows());
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_Body", "children"), "[\"agentsC_head\",\"agentsC_still\"]");
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_more", "text"), "none");
}

static void t_agents_states(ctest_t *test) {
    const char *rows;
    for (uint8_t state = 0; state < PANEL_STATES; state++) {
        agents_reset(1, 1, 0);
        agents_set_row(0, 6, "Quince", "State");
        agents_sample.rows[0].state = state;
        CHECK(test, agents_shows());
        rows = panel_kit_data("/agentsC/rows");
        CHECK(test, strstr(rows, parts_look_of(state)->word) != NULL);
        if (state == PANEL_IS_NEEDS_YOU) CHECK(test, strstr(rows, "\"tone\":\"warning\"") != NULL);
    }
}

static void t_agents_clock(ctest_t *test) {
    agents_reset(2, 2, 0);
    agents_set_row(0, 301, "Quince", "Alpha");
    agents_set_row(1, 302, "Medlar", "Beta");
    agents_sample.rows[0].since_s = agents_sample.head.now_s - 720;
    CHECK(test, agents_shows());
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_row", "action"), agents_open);
    strncpy(agents_rows_copy, panel_kit_data("/agentsC/rows"), AGENTS_COPY - 1);
    CHECK(test, strstr(agents_rows_copy, "\"id\":\"301\"") < strstr(agents_rows_copy, "\"id\":\"302\""));
    agents_sample.head.now_s += 61;
    CHECK(test, agents_shows());
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_row", "action"), agents_open);
    strncpy(agents_rows_copy, panel_kit_data("/agentsC/rows"), AGENTS_COPY - 1);
    CHECK(test, strstr(agents_rows_copy, "\"id\":\"301\"") < strstr(agents_rows_copy, "\"id\":\"302\""));
    CHECK(test, strstr(agents_rows_copy, "for 13 min") != NULL);
}

static void t_agents_unsound(ctest_t *test) {
    panels_pen pen = {.fault = A2UI_VIEW_BAD_ARG};
    memset(&agents_sample, 0, sizeof agents_sample);
    CHECK(test, !agents_shows());
    CHECK_EQ_U64(test, agents_draw(&pen, &agents_sample), 0);
    CHECK_EQ_U64(test, agents_draw(NULL, NULL), 0);
    agents_reset(PANEL_LIST_MOST + 1, PANEL_LIST_MOST + 1, 0);
    CHECK(test, !agents_shows());
    CHECK_EQ_U64(test, agents_draw(&pen, &agents_sample), 0);
    agents_reset(2, 1, 0);
    CHECK(test, !agents_shows());
    CHECK_EQ_U64(test, agents_draw(&pen, &agents_sample), 0);
    agents_reset(1, 1, 2);
    CHECK(test, !agents_shows());
    CHECK_EQ_U64(test, agents_draw(&pen, &agents_sample), 0);
}

static void t_agents_foreign_text(ctest_t *test) {
    agents_reset(1, 1, 0);
    agents_set_row(0, 77, "Quince", "a\"b\\c {\"@path\":\"/x\"}");
    panel_words_set(&agents_sample.rows[0].doing, agents_str("d\"\\{\"k\":1}"));
    CHECK(test, agents_shows());
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_row_title", "juiVerbatim"), "true");
    CHECK_EQ_STR(test, panel_kit_prop("agentsC_row_note", "juiVerbatim"), "true");
    CHECK(test, strstr(panel_kit_data("/agentsC/rows"), "\"title\":\"a\\\"b\\\\c {\\\"@path\\\":\\\"/x\\\"}\"") != NULL);
}

CTEST_SUITE("agents",
            {"judge", t_agents_judge},
            {"none_one_most", t_agents_none_one_most},
            {"second_line_and_still", t_agents_second_line_and_still},
            {"still_line_has_its_place", t_agents_still_line_has_its_place},
            {"states", t_agents_states},
            {"clock", t_agents_clock},
            {"unsound", t_agents_unsound},
            {"foreign_text", t_agents_foreign_text})
