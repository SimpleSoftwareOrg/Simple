#include "apps/factory/panels/foryou/foryou.h"

#include <string.h>

#include "apps/factory/panels/panel/tests/panel_kit.h"
#include "ctest/ctest.h"

enum { FORYOU_LIMIT = FORYOU_PARTS + 1, FORYOU_COPY = 4096 };

static foryou_facts foryou_sample;
static const char foryou_open[] = "{\"event\":{\"name\":\"foryou.open\",\"context\":{\"row\":{\"@path\":\"id\"}}}}";
static char foryou_rows_copy[FORYOU_COPY];
static char foryou_long_text[PANEL_WORDS_MOST + 1];
static char foryou_long_note[PANEL_WORDS_MOST + 1];
static char foryou_long_proj[PANEL_PROJECT_MOST + 1];
static uint32_t foryou_drawn;

static core_str_t foryou_str(const char *words) {
    return core_str_from_cstr(words);
}

static uint32_t foryou_wrap(panels_pen *pen, const void *facts) {
    foryou_drawn = foryou_draw(pen, facts);
    return foryou_drawn;
}

static bool foryou_shows(void) {
    const panel_kit_panel panel = {.name = "foryou", .draw = foryou_wrap, .parts_max = FORYOU_LIMIT};
    return panel_kit_draws(&panel, &foryou_sample);
}

static void foryou_reset(uint32_t count, uint32_t total) {
    memset(&foryou_sample, 0, sizeof foryou_sample);
    foryou_sample.head = panel_kit_head();
    foryou_sample.head.total = total;
    foryou_sample.count = count;
}

static void foryou_set_entry(uint32_t index, uint64_t key, const char *proj_name, const char *title) {
    panel_entry *entry = &foryou_sample.rows[index];
    entry->key = key;
    entry->since_s = foryou_sample.head.now_s - 720;
    entry->kind = PANEL_ENTRY_READY;
    entry->state = PANEL_IS_NEEDS_YOU;
    entry->times = 1;
    panel_words_set(&entry->title, foryou_str(title));
    if (proj_name != NULL) (void)panel_project_set(&entry->project, index + 7, foryou_str(proj_name));
}

static void foryou_fill_max(void) {
    memset(foryou_long_text, 'T', PANEL_WORDS_MOST);
    foryou_long_text[PANEL_WORDS_MOST] = '\0';
    memset(foryou_long_note, 'N', PANEL_WORDS_MOST);
    foryou_long_note[PANEL_WORDS_MOST] = '\0';
    memset(foryou_long_proj, 'P', PANEL_PROJECT_MOST);
    foryou_long_proj[PANEL_PROJECT_MOST] = '\0';
    foryou_reset(PANEL_LIST_MOST, PANEL_LIST_MOST);
    foryou_sample.head.now_s = UINT64_MAX;
    foryou_sample.head.heard_s = UINT64_MAX - 180;
    for (uint32_t index = 0; index < PANEL_LIST_MOST; index++) {
        panel_entry *entry = &foryou_sample.rows[index];
        foryou_set_entry(index, 100 + index, foryou_long_proj, foryou_long_text);
        entry->since_s = 1;
        entry->times = UINT32_MAX;
        entry->waits = UINT32_MAX;
        panel_words_set(&entry->note, foryou_str(foryou_long_note));
    }
}

static void t_foryou_judge(ctest_t *test) {
    const panel_kit_panel panel = {.name = "foryou", .draw = foryou_draw, .facts = &foryou_sample,
                                   .facts_bytes = sizeof foryou_sample, .parts_max = FORYOU_LIMIT};
    foryou_reset(1, 1);
    foryou_set_entry(0, 42, "Quince", "Review patch");
    CHECK_EQ_I64(test, panel_kit_judge(&panel), PANEL_KIT_FINE);
}

static void t_foryou_none_one_most(ctest_t *test) {
    const char *rows;
    foryou_reset(0, 0);
    CHECK(test, foryou_shows());
    CHECK_EQ_U64(test, foryou_drawn, 1 + PARTS_HEAD);
    CHECK_EQ_STR(test, panel_kit_prop("foryouC_Body", "children"), "[\"foryouC_head\"]");
    foryou_reset(1, 1);
    foryou_set_entry(0, 10, "Quince", "One item");
    CHECK(test, foryou_shows());
    CHECK_EQ_STR(test, panel_kit_prop("foryouC_more", "text"), "\"\"");
    foryou_fill_max();
    CHECK(test, foryou_shows());
    CHECK(test, foryou_drawn <= FORYOU_PARTS);
    rows = panel_kit_data("/foryouC/rows");
    CHECK(test, strstr(rows, foryou_long_proj) != NULL);
    CHECK(test, strstr(rows, "213503982334601 days") != NULL);
    CHECK(test, strstr(rows, foryou_long_text) != NULL);
    CHECK(test, strstr(rows, foryou_long_note) == NULL);
    foryou_sample.head.total = 1000000;
    CHECK(test, foryou_shows());
    CHECK_EQ_STR(test, panel_kit_prop("foryouC_more", "text"), "\"999988 more\"");
}

static void t_foryou_zero_with_total(ctest_t *test) {
    foryou_reset(0, 5);
    CHECK(test, foryou_shows());
    CHECK_EQ_STR(test, panel_kit_prop("foryouC_Body", "children"), "[\"foryouC_head\"]");
    CHECK_EQ_STR(test, panel_kit_prop("foryouC_more", "text"), "none");
}

static void t_foryou_note_limit(ctest_t *test) {
    foryou_reset(1, 1);
    foryou_sample.head.now_s = UINT64_MAX;
    foryou_sample.head.heard_s = UINT64_MAX - 180;
    memset(foryou_long_proj, 'P', PANEL_PROJECT_MOST);
    foryou_long_proj[PANEL_PROJECT_MOST] = '\0';
    memset(foryou_long_note, 'N', 98);
    foryou_long_note[98] = '\0';
    foryou_set_entry(0, 1, foryou_long_proj, "Title");
    foryou_sample.rows[0].since_s = 1;
    foryou_sample.rows[0].times = UINT32_MAX;
    foryou_sample.rows[0].waits = UINT32_MAX;
    panel_words_set(&foryou_sample.rows[0].note, foryou_str(foryou_long_note));
    CHECK(test, foryou_shows());
    CHECK(test, strstr(panel_kit_data("/foryouC/rows"), foryou_long_note) != NULL);
    foryou_long_note[98] = 'N';
    foryou_long_note[99] = '\0';
    panel_words_set(&foryou_sample.rows[0].note, foryou_str(foryou_long_note));
    CHECK(test, foryou_shows());
    CHECK(test, strstr(panel_kit_data("/foryouC/rows"), foryou_long_note) == NULL);
    CHECK(test, strstr(panel_kit_data("/foryouC/rows"), "213503982334601 days") != NULL);
}

static void t_foryou_second_line(ctest_t *test) {
    const char *rows;
    foryou_reset(3, 3);
    foryou_sample.head.scope = PANEL_SCOPE_EVERY;
    foryou_sample.head.project = (panel_project){0};
    foryou_set_entry(0, 1, "Quince", "First");
    foryou_sample.rows[0].times = 4;
    foryou_sample.rows[0].waits = 3;
    panel_words_set(&foryou_sample.rows[0].note, foryou_str("short note"));
    foryou_set_entry(1, 2, "Medlar", "Second");
    foryou_sample.rows[1].since_s = 0;
    foryou_sample.rows[1].waits = 1;
    foryou_sample.rows[1].kind = 99;
    foryou_set_entry(2, 3, NULL, "Third");
    foryou_sample.rows[2].kind = PANEL_ENTRY_DISK;
    CHECK(test, foryou_shows());
    rows = panel_kit_data("/foryouC/rows");
    CHECK(test, strstr(rows, "Quince, finished run, waits 12 min, changed 4 times, 3 pieces of work wait for it, short note") != NULL);
    CHECK(test, strstr(rows, "Medlar, something, 1 piece of work waits for it\"") != NULL);
    CHECK(test, strstr(rows, "0 min") == NULL);
    CHECK(test, strstr(rows, "56 years") == NULL);
    CHECK(test, strstr(rows, "no project, disk, waits 12 min\"") != NULL);
}

static void t_foryou_kinds_and_states(ctest_t *test) {
    static const char *const kinds[] = {"finished run", "failed run", "started", "finished", "published", "landed", "disk",
                                        "unfinished run"};
    for (uint8_t kind = PANEL_ENTRY_READY; kind <= PANEL_ENTRY_UNFINISHED; kind++) {
        foryou_reset(1, 1);
        foryou_set_entry(0, 5, "Quince", "Kind");
        foryou_sample.rows[0].kind = kind;
        CHECK(test, foryou_shows());
        CHECK(test, strstr(panel_kit_data("/foryouC/rows"), kinds[kind - 1]) != NULL);
    }
    for (uint8_t state = 0; state < PANEL_STATES; state++) {
        foryou_reset(1, 1);
        foryou_set_entry(0, 6, "Quince", "State");
        foryou_sample.rows[0].state = state;
        CHECK(test, foryou_shows());
        CHECK(test, strstr(panel_kit_data("/foryouC/rows"), parts_look_of(state)->word) != NULL);
    }
}

static void t_foryou_clock(ctest_t *test) {
    foryou_reset(2, 2);
    foryou_set_entry(0, 101, "Quince", "Alpha");
    foryou_set_entry(1, 102, "Medlar", "Beta");
    CHECK(test, foryou_shows());
    CHECK_EQ_STR(test, panel_kit_prop("foryouC_row", "action"), foryou_open);
    strncpy(foryou_rows_copy, panel_kit_data("/foryouC/rows"), FORYOU_COPY - 1);
    CHECK(test, strstr(foryou_rows_copy, "\"id\":\"101\"") < strstr(foryou_rows_copy, "\"id\":\"102\""));
    foryou_sample.head.now_s += 61;
    CHECK(test, foryou_shows());
    CHECK_EQ_STR(test, panel_kit_prop("foryouC_row", "action"), foryou_open);
    strncpy(foryou_rows_copy, panel_kit_data("/foryouC/rows"), FORYOU_COPY - 1);
    CHECK(test, strstr(foryou_rows_copy, "\"id\":\"101\"") < strstr(foryou_rows_copy, "\"id\":\"102\""));
    CHECK(test, strstr(foryou_rows_copy, "waits 13 min") != NULL);
}

static void t_foryou_unsound(ctest_t *test) {
    panels_pen pen = {.fault = A2UI_VIEW_BAD_ARG};
    memset(&foryou_sample, 0, sizeof foryou_sample);
    CHECK(test, !foryou_shows());
    CHECK_EQ_U64(test, foryou_draw(&pen, &foryou_sample), 0);
    CHECK_EQ_U64(test, foryou_draw(NULL, NULL), 0);
    foryou_reset(PANEL_LIST_MOST + 1, PANEL_LIST_MOST + 1);
    CHECK(test, !foryou_shows());
    CHECK_EQ_U64(test, foryou_draw(&pen, &foryou_sample), 0);
    foryou_reset(2, 1);
    CHECK(test, !foryou_shows());
    CHECK_EQ_U64(test, foryou_draw(&pen, &foryou_sample), 0);
}

static void t_foryou_foreign_text(ctest_t *test) {
    foryou_reset(1, 1);
    foryou_set_entry(0, 77, "Quince", "a\"b\\c {\"@path\":\"/x\"}");
    panel_words_set(&foryou_sample.rows[0].note, foryou_str("n\"\\{\"k\":1}"));
    CHECK(test, foryou_shows());
    CHECK_EQ_STR(test, panel_kit_prop("foryouC_row_title", "juiVerbatim"), "true");
    CHECK_EQ_STR(test, panel_kit_prop("foryouC_row_note", "juiVerbatim"), "true");
    CHECK(test, strstr(panel_kit_data("/foryouC/rows"), "\"title\":\"a\\\"b\\\\c {\\\"@path\\\":\\\"/x\\\"}\"") != NULL);
}

CTEST_SUITE("foryou",
            {"judge", t_foryou_judge},
            {"none_one_most", t_foryou_none_one_most},
            {"zero_with_total", t_foryou_zero_with_total},
            {"note_limit", t_foryou_note_limit},
            {"second_line", t_foryou_second_line},
            {"kinds_and_states", t_foryou_kinds_and_states},
            {"clock", t_foryou_clock},
            {"unsound", t_foryou_unsound},
            {"foreign_text", t_foryou_foreign_text})
