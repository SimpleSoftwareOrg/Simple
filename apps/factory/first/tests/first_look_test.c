#include <string.h>

#include "apps/factory/first/tests/first_golden.h"
#include "apps/factory/first/tests/first_kit.h"
#include "ctest/ctest.h"

enum { LONG_TITLE = 100, LONG_REPORT = 1000, OTHER_TEXTS = 12288, OLD_PAGE = 65536 };

static char old_page[OLD_PAGE];
static char long_title[LONG_TITLE + 1];
static char long_report[LONG_REPORT + 1];
static run_ledger_said long_said;

static void open_patch(uint8_t what) {
    first_kit_view.patch = (run_screen_patch){.run_id = 1, .open = 1, .what = what, .read = {.run_id = 1}};
}

static void t_the_first_page_stands_in_front(ctest_t *test) {
    first_kit_open();
    CHECK(test, first_kit_draws());
    CHECK(test, first_kit_has("{\"id\":\"root\",\"component\":\"Card\",\"child\":\"first_tabs\"}"));
    CHECK(test, first_kit_has("{\"title\":\"Runs\",\"child\":\"run_page\"}"));
    CHECK(test, first_kit_has(first_golden_data) && first_kit_has(first_golden_empty));
}

static void t_an_open_page_takes_the_place_and_gives_it_back(ctest_t *test) {
    first_kit_open();
    CHECK(test, first_kit_draws());
    open_patch(RUN_SHOW_PATCH);
    CHECK(test, first_kit_turns());
    CHECK(test, first_kit_has("\"component\":\"Card\",\"child\":\"run_page\"") && first_kit_has("\"child\":\"first_behind\""));
    CHECK(test, !first_kit_has("{\"title\":\"Runs\",\"child\":\"run_page\"}"));
    first_kit_view.patch.open = 0;
    CHECK(test, first_kit_turns());
    CHECK(test, first_kit_has("\"component\":\"Card\",\"child\":\"first_tabs\""));
    CHECK(test, first_kit_has("{\"title\":\"Runs\",\"child\":\"run_page\"}"));
}

static bool kept_line(char *line) {
    static const char root_end[] = "\"child\":\"run_page\"},";
    char *parts = strstr(line, root_end);
    char *end = line + strlen(line);
    if (parts == NULL) return first_kit_has(line);
    end[-3] = '\0';
    return first_kit_has(parts + sizeof root_end - 1u);
}

static uint32_t old_lines_lost(void) {
    uint32_t lost = 0;
    if (!first_kit_draws_runs() || strlen(first_kit_text()) >= sizeof old_page) return UINT32_MAX;
    memcpy(old_page, first_kit_text(), strlen(first_kit_text()) + 1u);
    if (!first_kit_draws()) return UINT32_MAX;
    for (char *line = strtok(old_page, "\n"); line != NULL; line = strtok(NULL, "\n")) lost += kept_line(line) ? 0u : 1u;
    return lost;
}

static void t_the_page_of_the_runs_is_whole_behind_its_tab(ctest_t *test) {
    const first_kit_run waits = {.title = "Show the seconds", .run_id = 1, .project = 2, .ago_s = 1, .phase = RUN_PHASE_READY};
    const first_kit_run works = {.title = "Ring the bell", .run_id = 2, .project = 1, .ago_s = 1, .phase = RUN_PHASE_RUNNING};
    first_kit_open();
    CHECK_EQ_U64(test, old_lines_lost(), 0);
    first_kit_says(first_kit_add(&waits), "The clock shows seconds now.");
    (void)first_kit_add(&works);
    CHECK_EQ_U64(test, old_lines_lost(), 0);
    CHECK(test, first_kit_has("Kettle") && first_kit_has("\"child\":\"first_tabs\""));
    open_patch(RUN_SHOW_PATCH);
    CHECK_EQ_U64(test, old_lines_lost(), 0);
}

static void t_nothing_new_sends_nothing(ctest_t *test) {
    first_kit_open();
    CHECK(test, first_kit_draws() && first_kit_turns());
    CHECK_EQ_STR(test, first_kit_text(), "");
}

static void t_forgotten_runs_are_said(ctest_t *test) {
    first_kit_open();
    CHECK(test, first_kit_draws() && !first_kit_has("\"foryouC\",\"first_older\""));
    first_kit_ledger.evicted = 1;
    CHECK(test, first_kit_turns() && first_kit_has("\"foryouC\",\"first_older\"") && !first_kit_has("deleteSurface"));
}

static void t_a_page_without_room_is_refused(ctest_t *test) {
    first_kit_open();
    first_kit_comps = 1;
    while (first_kit_comps < FIRST_COMPS && !first_kit_draws()) first_kit_comps++;
    CHECK(test, first_kit_comps > 1 && first_kit_has(first_golden_empty));
}

static void put_long(uint64_t run_id, uint8_t phase) {
    const first_kit_run run = {.title = long_title, .run_id = run_id, .project = 2, .ago_s = 1, .phase = phase};
    run_ledger_row *row = first_kit_add(&run);
    row->said = long_said;
    if (phase == RUN_PHASE_PUBLISHED) first_kit_pull(row, RUN_PULL_OPEN);
}

static bool turned_to(const char *word) {
    return first_kit_turns() && first_kit_has(word) && !first_kit_has("deleteSurface");
}

static void t_no_change_throws_the_page_away(ctest_t *test) {
    first_kit_open();
    CHECK(test, first_kit_draws());
    put_long(1, RUN_PHASE_RUNNING);
    CHECK(test, turned_to("At work now (1)"));
    put_long(2, RUN_PHASE_READY);
    CHECK(test, turned_to("Waiting for your answer (1)"));
    open_patch(RUN_SHOW_PATCH);
    CHECK(test, turned_to("\"path\":\"/patch\""));
    first_kit_view.patch.open = 0;
    put_long(3, RUN_PHASE_PUBLISHED);
    CHECK(test, turned_to("newest runs first (1)"));
    first_kit_ledger.used = 0;
    CHECK(test, turned_to("Nothing new"));
    first_kit_sight.ledger = NULL;
    CHECK(test, turned_to("Not known"));
}

static void t_the_longest_lists_fit(ctest_t *test) {
    first_kit_open();
    memset(long_title, '"', LONG_TITLE);
    memset(long_report, '"', LONG_REPORT);
    first_kit_says(&first_kit_ledger.rows[0], long_report);
    long_said = first_kit_ledger.rows[0].said;
    for (uint32_t index = 0; index < PANEL_LIST_MOST; index++) {
        put_long(3 * index + 1, RUN_PHASE_READY);
        put_long(3 * index + 2, RUN_PHASE_RUNNING);
        put_long(3 * index + 3, RUN_PHASE_PUBLISHED);
    }
    CHECK(test, first_kit_draws());
    CHECK_EQ_U64(test, first_kit_facts.foryou.count + first_kit_facts.agents.count + first_kit_facts.news.count, 3 * PANEL_LIST_MOST);
    CHECK(test, strlen(first_kit_text()) + OTHER_TEXTS <= UISCREENS_UNIT_MAX);
}

CTEST_SUITE("first_look",
            {"the_first_page_stands_in_front", t_the_first_page_stands_in_front},
            {"an_open_page_takes_the_place_and_gives_it_back", t_an_open_page_takes_the_place_and_gives_it_back},
            {"the_page_of_the_runs_is_whole_behind_its_tab", t_the_page_of_the_runs_is_whole_behind_its_tab},
            {"nothing_new_sends_nothing", t_nothing_new_sends_nothing},
            {"no_change_throws_the_page_away", t_no_change_throws_the_page_away},
            {"forgotten_runs_are_said", t_forgotten_runs_are_said},
            {"a_page_without_room_is_refused", t_a_page_without_room_is_refused},
            {"the_longest_lists_fit", t_the_longest_lists_fit})
