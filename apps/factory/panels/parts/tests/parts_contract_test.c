#include <string.h>

#include "apps/factory/panels/panel/tests/panel_kit.h"
#include "apps/factory/panels/parts/parts.h"
#include "ctest/ctest.h"

enum { CONTRACT_ROOM = PANEL_KIT_FACTS / sizeof(uint64_t), CONTRACT_PARTS = 5 + PARTS_LIST };

static const panel_row *contract_row;
static uint64_t contract_facts[CONTRACT_ROOM];
static const char contract_path[] = "{\"event\":{\"name\":\"foryou.go\",\"context\":{\"at\":{\"@path\":\"/foryouC/at\"}}}}";

static uint32_t contract_draw(panels_pen *pen, const void *facts) {
    panels_part(pen, "", "Column");
    panels_children(pen, "head");
    return 1 + parts_head(pen, contract_row, facts);
}

static uint32_t contract_words(panels_pen *pen, const char *words) {
    panels_part(pen, "", "Text");
    panels_text(pen, "text", core_str_from_cstr(words));
    return 1;
}

static uint32_t contract_no_project(panels_pen *pen, const void *facts) {
    const panel_head *head = facts;
    if (!panel_sound(head)) return 0;
    if (panel_news_of(head) == PANEL_NOT_KNOWN) return contract_words(pen, "Not known yet what waits for you");
    return contract_words(pen, "Nothing waits for you, figures from 3 min ago");
}

static uint32_t contract_no_age(panels_pen *pen, const void *facts) {
    const panel_head *head = facts;
    if (!panel_sound(head)) return 0;
    if (panel_news_of(head) == PANEL_NOT_KNOWN) return contract_words(pen, "Quince: Not known yet what waits for you");
    return contract_words(pen, "Quince: Nothing waits for you");
}

static uint32_t contract_one_sentence(panels_pen *pen, const void *facts) {
    return panel_sound(facts) ? contract_words(pen, "Quince: Nothing waits for you, figures from 3 min ago") : 0;
}

static uint32_t contract_clock(panels_pen *pen, const void *facts) {
    const panel_head *head = facts;
    char bytes[32];
    core_buf_t line;
    parts_value value;
    parts_button_of button = {.words = "Go", .press = {.word = "go", .count = 1}};
    if (!core_buf_init(&line, bytes, sizeof bytes)) return 0;
    core_buf_put_u64(&line, head->now_s);
    button.press.values = &value;
    value = (parts_value){.name = "at", .text = core_buf_str(&line)};
    panels_part(pen, "", "Column");
    panels_children(pen, "head go");
    return 1 + parts_head(pen, contract_row, head) + parts_button(pen, "go", &button);
}

static uint32_t contract_bound_clock(panels_pen *pen, const void *facts) {
    const panel_head *head = facts;
    char bytes[32];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return 0;
    core_buf_put_u64(&line, head->now_s);
    panels_part(pen, "", "Column");
    panels_children(pen, "head go");
    panels_part(pen, "go", "Button");
    panels_child(pen, "go_t");
    panels_prop(pen, "action", contract_path);
    panels_part(pen, "go_t", "Text");
    panels_text(pen, "text", core_str_from_cstr("Go"));
    panels_data(pen, "at", core_buf_str(&line));
    return 3 + parts_head(pen, contract_row, head);
}

static void contract_fill(const void *facts, uint32_t index, parts_row *row, core_buf_t *note) {
    const panel_head *head = facts;
    row->key = head->now_s + index;
    row->title = core_str_from_cstr("Count the rows");
    panel_put_second(note, &head->project, "run", 41);
}

static uint32_t contract_row_clock(panels_pen *pen, const void *facts) {
    const parts_rows list = {.facts = facts, .fill = contract_fill, .open = "open", .count = 1, .total = 1};
    panels_part(pen, "", "Column");
    panels_children(pen, "head rows more");
    return 1 + parts_head(pen, contract_row, facts) + parts_list(pen, &list);
}

static uint32_t contract_filled(panels_pen *pen, const panel_head *head, core_str_t project, uint64_t since_s) {
    char bytes[PANEL_WHERE_MOST];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return 0;
    core_buf_put_str(&line, project);
    core_buf_put_str(&line, core_str_from_cstr(", waits since "));
    panel_put_age(&line, panel_age_s(head, since_s));
    return contract_words(pen, bytes);
}

static uint32_t contract_other_age(panels_pen *pen, const void *facts) {
    const panel_head *head = facts;
    if (!panel_sound(head) || head->total == 0) return contract_draw(pen, facts);
    return contract_filled(pen, head, panel_project_str(&head->project), head->since_s);
}

static uint32_t contract_no_filled_project(panels_pen *pen, const void *facts) {
    const panel_head *head = facts;
    if (!panel_sound(head) || head->total == 0) return contract_draw(pen, facts);
    return contract_filled(pen, head, core_str_from_cstr("Quince"), head->heard_s);
}

static uint32_t contract_says_nothing(panels_pen *pen, const void *facts) {
    panel_head head = *(const panel_head *)facts;
    head.total = 0;
    head.good_for_s = head.now_s;
    return panel_sound(facts) ? contract_draw(pen, &head) : 0;
}

static uint32_t contract_unsound(panels_pen *pen, const void *facts) {
    panel_head head = *(const panel_head *)facts;
    if (head.scope == PANEL_SCOPE_NOT_SAID) head.scope = PANEL_SCOPE_ONE;
    return contract_draw(pen, &head);
}

static panel_kit_fault contract_judge(const panel_row *row, panels_draw_fn draw) {
    const panel_head head = panel_kit_head();
    memset(contract_facts, 0, sizeof contract_facts);
    memcpy(contract_facts, &head, sizeof head);
    contract_row = row;
    return panel_kit_judge(&(panel_kit_panel){.name = row->name, .draw = draw, .facts = contract_facts,
                                              .facts_bytes = row->facts_bytes, .parts_max = CONTRACT_PARTS});
}

static void t_every_panel_of_the_table_keeps_the_contract(ctest_t *test) {
    for (uint32_t index = 0; index < PANEL_NAMES; index++) CHECK_EQ_I64(test, contract_judge(panel_at(index), contract_draw), PANEL_KIT_FINE);
}

static void t_the_judge_finds_each_fault(ctest_t *test) {
    const panel_row *row = panel_at(0);
    CHECK_EQ_I64(test, contract_judge(row, contract_no_project), PANEL_KIT_NO_PROJECT);
    CHECK_EQ_I64(test, contract_judge(row, contract_no_age), PANEL_KIT_NO_AGE);
    CHECK_EQ_I64(test, contract_judge(row, contract_one_sentence), PANEL_KIT_ONE_SENTENCE);
    CHECK_EQ_I64(test, contract_judge(row, contract_clock), PANEL_KIT_CLOCK_IN_PRESS);
    CHECK_EQ_I64(test, contract_judge(row, contract_unsound), PANEL_KIT_DRAWS_UNSOUND);
}

static void t_the_judge_looks_at_filled_facts(ctest_t *test) {
    const panel_row *row = panel_at(0);
    CHECK_EQ_I64(test, contract_judge(row, contract_other_age), PANEL_KIT_NO_AGE);
    CHECK_EQ_I64(test, contract_judge(row, contract_no_filled_project), PANEL_KIT_NO_PROJECT);
    CHECK_EQ_I64(test, contract_judge(row, contract_says_nothing), PANEL_KIT_SAYS_NOTHING);
}

static void t_the_judge_follows_what_a_press_points_to(ctest_t *test) {
    const panel_row *row = panel_at(0);
    CHECK_EQ_I64(test, contract_judge(row, contract_bound_clock), PANEL_KIT_CLOCK_IN_PRESS);
    CHECK_EQ_I64(test, contract_judge(row, contract_row_clock), PANEL_KIT_CLOCK_IN_PRESS);
}

static void t_a_name_outside_the_table_is_no_panel(ctest_t *test) {
    static panel_row row;
    row = *panel_at(0);
    row.name = "machines";
    CHECK_EQ_I64(test, contract_judge(&row, contract_draw), PANEL_KIT_NO_ROW);
    row = *panel_at(0);
    row.facts_bytes -= sizeof(uint64_t);
    CHECK_EQ_I64(test, contract_judge(&row, contract_draw), PANEL_KIT_NO_ROW);
}

CTEST_SUITE("parts_contract",
            {"every_panel_of_the_table_keeps_the_contract", t_every_panel_of_the_table_keeps_the_contract},
            {"the_judge_finds_each_fault", t_the_judge_finds_each_fault},
            {"the_judge_looks_at_filled_facts", t_the_judge_looks_at_filled_facts},
            {"the_judge_follows_what_a_press_points_to", t_the_judge_follows_what_a_press_points_to},
            {"a_name_outside_the_table_is_no_panel", t_a_name_outside_the_table_is_no_panel})
