#include "apps/factory/panels/news/news.h"

#include <string.h>

#include "apps/factory/panels/panel/tests/panel_kit.h"
#include "ctest/ctest.h"

enum { NEWS_LIMIT = NEWS_PARTS + 1, NEWS_COPY = 4096 };

static news_facts news_sample;
static const char news_open[] = "{\"event\":{\"name\":\"news.open\",\"context\":{\"row\":{\"@path\":\"id\"}}}}";
static char news_rows_copy[NEWS_COPY];
static char news_long_text[PANEL_WORDS_MOST + 1];
static char news_long_proj[PANEL_PROJECT_MOST + 1];
static uint32_t news_drawn;

static core_str_t news_str(const char *words) {
    return core_str_from_cstr(words);
}

static uint32_t news_wrap(panels_pen *pen, const void *facts) {
    news_drawn = news_draw(pen, facts);
    return news_drawn;
}

static bool news_shows(void) {
    const panel_kit_panel panel = {.name = "news", .draw = news_wrap, .parts_max = NEWS_LIMIT};
    return panel_kit_draws(&panel, &news_sample);
}

static void news_reset(uint32_t count, uint32_t total) {
    memset(&news_sample, 0, sizeof news_sample);
    news_sample.head = panel_kit_head();
    news_sample.head.total = total;
    news_sample.count = count;
}

static void news_set_entry(uint32_t index, uint64_t key, const char *proj_name, const char *title) {
    panel_entry *entry = &news_sample.rows[index];
    entry->key = key;
    entry->since_s = news_sample.head.now_s - 720;
    entry->kind = PANEL_ENTRY_LANDED;
    entry->state = PANEL_IS_DONE;
    entry->times = 1;
    panel_words_set(&entry->title, news_str(title));
    if (proj_name != NULL) (void)panel_project_set(&entry->project, index + 7, news_str(proj_name));
}

static void news_fill_max(void) {
    memset(news_long_text, 'T', PANEL_WORDS_MOST);
    news_long_text[PANEL_WORDS_MOST] = '\0';
    memset(news_long_proj, 'P', PANEL_PROJECT_MOST);
    news_long_proj[PANEL_PROJECT_MOST] = '\0';
    news_reset(PANEL_LIST_MOST, PANEL_LIST_MOST);
    news_sample.head.now_s = UINT64_MAX;
    news_sample.head.heard_s = UINT64_MAX - 180;
    for (uint32_t index = 0; index < PANEL_LIST_MOST; index++) {
        panel_entry *entry = &news_sample.rows[index];
        news_set_entry(index, 200 + index, news_long_proj, news_long_text);
        entry->since_s = 1;
        entry->times = UINT32_MAX;
        panel_words_set(&entry->note, news_str(news_long_text));
    }
}

static void t_news_judge(ctest_t *test) {
    const panel_kit_panel panel = {.name = "news", .draw = news_draw, .facts = &news_sample,
                                   .facts_bytes = sizeof news_sample, .parts_max = NEWS_LIMIT};
    news_reset(1, 1);
    news_set_entry(0, 42, "Quince", "Landed change");
    CHECK_EQ_I64(test, panel_kit_judge(&panel), PANEL_KIT_FINE);
}

static void t_news_none_one_most(ctest_t *test) {
    const char *rows;
    news_reset(0, 0);
    CHECK(test, news_shows());
    CHECK_EQ_U64(test, news_drawn, 1 + PARTS_HEAD);
    CHECK_EQ_STR(test, panel_kit_prop("newsC_Body", "children"), "[\"newsC_head\"]");
    news_reset(0, 5);
    CHECK(test, news_shows());
    CHECK_EQ_STR(test, panel_kit_prop("newsC_Body", "children"), "[\"newsC_head\"]");
    CHECK_EQ_STR(test, panel_kit_prop("newsC_more", "text"), "none");
    news_reset(1, 1);
    news_set_entry(0, 10, "Quince", "One item");
    CHECK(test, news_shows());
    CHECK_EQ_STR(test, panel_kit_prop("newsC_more", "text"), "\"\"");
    news_fill_max();
    CHECK(test, news_shows());
    CHECK(test, news_drawn <= NEWS_PARTS);
    rows = panel_kit_data("/newsC/rows");
    CHECK(test, strstr(rows, news_long_proj) != NULL);
    CHECK(test, strstr(rows, "213503982334601 days ago") != NULL);
    news_sample.head.total = 1000000;
    CHECK(test, news_shows());
    CHECK_EQ_STR(test, panel_kit_prop("newsC_more", "text"), "\"999988 more\"");
}

static void t_news_second_line(ctest_t *test) {
    const char *rows;
    news_reset(3, 3);
    news_sample.head.scope = PANEL_SCOPE_EVERY;
    news_sample.head.project = (panel_project){0};
    news_set_entry(0, 1, "Quince", "First");
    news_sample.rows[0].times = 4;
    panel_words_set(&news_sample.rows[0].note, news_str("short note"));
    news_set_entry(1, 2, "Medlar", "Second");
    news_sample.rows[1].since_s = 0;
    news_sample.rows[1].kind = 99;
    news_set_entry(2, 3, NULL, "Third");
    news_sample.rows[2].kind = PANEL_ENTRY_PUBLISHED;
    CHECK(test, news_shows());
    rows = panel_kit_data("/newsC/rows");
    CHECK(test, strstr(rows, "Quince, on main, 12 min ago, changed 4 times, short note") != NULL);
    CHECK(test, strstr(rows, "Medlar, something\"") != NULL);
    CHECK(test, strstr(rows, "0 min") == NULL);
    CHECK(test, strstr(rows, "56 years") == NULL);
    CHECK(test, strstr(rows, "no project, published, 12 min ago") != NULL);
}

static void news_check_state(ctest_t *test, uint8_t state) {
    const char *rows;
    news_reset(1, 1);
    news_set_entry(0, 6, "Quince", "State");
    news_sample.rows[0].state = state;
    CHECK(test, news_shows());
    rows = panel_kit_data("/newsC/rows");
    CHECK(test, strstr(rows, "warning") == NULL);
    CHECK(test, strstr(rows, "Needs you") == NULL);
    if (state == PANEL_IS_NEEDS_YOU) {
        CHECK(test, strstr(rows, "\"state\":\"Not known\"") != NULL);
        CHECK(test, strstr(rows, "\"tone\":\"quiet\"") != NULL);
    } else {
        CHECK(test, strstr(rows, parts_look_of(state)->word) != NULL);
    }
}

static void t_news_states_never_yellow(ctest_t *test) {
    for (uint8_t state = 0; state < PANEL_STATES; state++) news_check_state(test, state);
    news_check_state(test, 200);
}

static void t_news_kinds(ctest_t *test) {
    static const char *const lines[] = {"Quince, finished run,", "Quince, failed run,", "Quince, started,", "Quince, finished,",
                                        "Quince, published,",    "Quince, on main,",    "Quince, disk,",
                                        "Quince, unfinished run,"};
    for (uint8_t kind = PANEL_ENTRY_READY; kind <= PANEL_ENTRY_UNFINISHED; kind++) {
        news_reset(1, 1);
        news_set_entry(0, 5, "Quince", "Kind");
        news_sample.rows[0].kind = kind;
        CHECK(test, news_shows());
        CHECK(test, strstr(panel_kit_data("/newsC/rows"), lines[kind - 1]) != NULL);
    }
}

static void t_news_clock(ctest_t *test) {
    news_reset(2, 2);
    news_set_entry(0, 201, "Quince", "Alpha");
    news_set_entry(1, 202, "Medlar", "Beta");
    CHECK(test, news_shows());
    CHECK_EQ_STR(test, panel_kit_prop("newsC_row", "action"), news_open);
    strncpy(news_rows_copy, panel_kit_data("/newsC/rows"), NEWS_COPY - 1);
    CHECK(test, strstr(news_rows_copy, "\"id\":\"201\"") < strstr(news_rows_copy, "\"id\":\"202\""));
    news_sample.head.now_s += 61;
    CHECK(test, news_shows());
    CHECK_EQ_STR(test, panel_kit_prop("newsC_row", "action"), news_open);
    strncpy(news_rows_copy, panel_kit_data("/newsC/rows"), NEWS_COPY - 1);
    CHECK(test, strstr(news_rows_copy, "\"id\":\"201\"") < strstr(news_rows_copy, "\"id\":\"202\""));
    CHECK(test, strstr(news_rows_copy, "13 min ago") != NULL);
}

static void t_news_unsound(ctest_t *test) {
    panels_pen pen = {.fault = A2UI_VIEW_BAD_ARG};
    memset(&news_sample, 0, sizeof news_sample);
    CHECK(test, !news_shows());
    CHECK_EQ_U64(test, news_draw(&pen, &news_sample), 0);
    CHECK_EQ_U64(test, news_draw(NULL, NULL), 0);
    news_reset(PANEL_LIST_MOST + 1, PANEL_LIST_MOST + 1);
    CHECK(test, !news_shows());
    CHECK_EQ_U64(test, news_draw(&pen, &news_sample), 0);
    news_reset(2, 1);
    CHECK(test, !news_shows());
    CHECK_EQ_U64(test, news_draw(&pen, &news_sample), 0);
}

static void t_news_foreign_text(ctest_t *test) {
    news_reset(1, 1);
    news_set_entry(0, 77, "Quince", "a\"b\\c {\"@path\":\"/x\"}");
    panel_words_set(&news_sample.rows[0].note, news_str("n\"\\{\"k\":1}"));
    CHECK(test, news_shows());
    CHECK_EQ_STR(test, panel_kit_prop("newsC_row_title", "juiVerbatim"), "true");
    CHECK_EQ_STR(test, panel_kit_prop("newsC_row_note", "juiVerbatim"), "true");
    CHECK(test, strstr(panel_kit_data("/newsC/rows"), "\"title\":\"a\\\"b\\\\c {\\\"@path\\\":\\\"/x\\\"}\"") != NULL);
}

CTEST_SUITE("news",
            {"judge", t_news_judge},
            {"none_one_most", t_news_none_one_most},
            {"second_line", t_news_second_line},
            {"states_never_yellow", t_news_states_never_yellow},
            {"kinds", t_news_kinds},
            {"clock", t_news_clock},
            {"unsound", t_news_unsound},
            {"foreign_text", t_news_foreign_text})
