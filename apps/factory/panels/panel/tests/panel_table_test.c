#include <string.h>

#include "apps/factory/panels/panel/panel_facts.h"
#include "ctest/ctest.h"

static void t_every_name_is_short_and_there_once(ctest_t *test) {
    for (uint32_t index = 0; index < PANEL_NAMES; index++) {
        const panel_row *row = panel_at(index);
        CHECK(test, strlen(row->name) > 0 && strlen(row->name) <= PANEL_NAME_MOST);
        CHECK(test, strspn(row->name, "abcdefghijklmnopqrstuvwxyz") == strlen(row->name));
        CHECK(test, strlen(row->title) > 0);
        CHECK(test, panel_find(core_str_from_cstr(row->name)) == row);
    }
    CHECK(test, panel_at(PANEL_NAMES) == NULL);
    CHECK(test, panel_find(core_str_from_cstr("machines")) == NULL);
}

static void t_not_known_and_empty_are_two_sentences(ctest_t *test) {
    for (uint32_t index = 0; index < PANEL_NAMES; index++) {
        const panel_row *row = panel_at(index);
        CHECK(test, strlen(row->empty) > 0 && strlen(row->empty) <= PANEL_SENTENCE_MOST);
        CHECK(test, strlen(row->unknown) > 0 && strlen(row->unknown) <= PANEL_SENTENCE_MOST);
        CHECK(test, strstr(row->unknown, row->empty) == NULL && strstr(row->empty, row->unknown) == NULL);
        CHECK(test, strncmp(row->unknown, "Not known", 9) == 0);
        CHECK(test, strncmp(row->empty, "Not known", 9) != 0);
    }
}

static void t_one_and_many_are_said(ctest_t *test) {
    for (uint32_t index = 0; index < PANEL_NAMES; index++) {
        const panel_row *row = panel_at(index);
        CHECK(test, strncmp(row->one, "1 ", 2) == 0);
        CHECK(test, strncmp(row->many, "# ", 2) == 0 && strchr(row->many + 1, '#') == NULL);
    }
}

static void t_a_struct_has_its_size(ctest_t *test) {
    static const size_t sizes[PANEL_NAMES] = {sizeof(foryou_facts), sizeof(news_facts), sizeof(agents_facts), sizeof(decision_facts),
                                              sizeof(code_facts), sizeof(log_facts), sizeof(release_facts), sizeof(report_facts),
                                              sizeof(work_facts), sizeof(request_facts)};
    size_t sum = 0;
    for (uint32_t index = 0; index < PANEL_NAMES; index++) {
        CHECK_EQ_U64(test, panel_at(index)->facts_bytes, sizes[index]);
        sum += sizes[index];
    }
    CHECK_EQ_U64(test, sum, 36016);
}

CTEST_SUITE("panel_table",
            {"every_name_is_short_and_there_once", t_every_name_is_short_and_there_once},
            {"not_known_and_empty_are_two_sentences", t_not_known_and_empty_are_two_sentences},
            {"one_and_many_are_said", t_one_and_many_are_said},
            {"a_struct_has_its_size", t_a_struct_has_its_size})
