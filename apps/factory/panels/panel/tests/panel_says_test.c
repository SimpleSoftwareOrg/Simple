#include <string.h>

#include "apps/factory/panels/panel/panel.h"
#include "ctest/ctest.h"

enum { SAYS_ROOM = 200 };

static char says_bytes[SAYS_ROOM];

static core_buf_t *says_line(void) {
    static core_buf_t line;
    (void)core_buf_init(&line, says_bytes, sizeof says_bytes);
    return &line;
}

static panel_head says_head(void) {
    panel_head head = {.now_s = 10000, .heard_s = 9820, .good_for_s = 600, .total = 6, .scope = PANEL_SCOPE_ONE};
    (void)panel_project_set(&head.project, 3, core_str_from_cstr("Quince"));
    return head;
}

static const char *says_sentence(const panel_head *head) {
    panel_put_sentence(says_line(), panel_find(core_str_from_cstr("foryou")), head);
    return says_bytes;
}

static const char *says_where(const panel_head *head) {
    panel_put_where(says_line(), head);
    return says_bytes;
}

static const char *says_age(uint64_t age_s) {
    panel_put_age(says_line(), age_s);
    return says_bytes;
}

static const char *says_words(const char *text) {
    static panel_words words;
    panel_words_set(&words, core_str_from_cstr(text));
    return words.text;
}

static void t_zeros_are_not_known(ctest_t *test) {
    const panel_head zeros = {0};
    CHECK_EQ_I64(test, panel_news_of(&zeros), PANEL_NOT_KNOWN);
    CHECK_EQ_STR(test, says_sentence(&zeros), "Not known yet what waits for you");
    CHECK_EQ_STR(test, says_where(&zeros), "project not known, no figures yet");
    CHECK(test, !panel_sound(&zeros));
}

static void t_the_four_news(ctest_t *test) {
    panel_head head = says_head();
    CHECK_EQ_I64(test, panel_news_of(&head), PANEL_THERE);
    head.total = 0;
    CHECK_EQ_I64(test, panel_news_of(&head), PANEL_EMPTY);
    head.heard_s = 9400;
    CHECK_EQ_I64(test, panel_news_of(&head), PANEL_EMPTY);
    head.heard_s = 9399;
    CHECK_EQ_I64(test, panel_news_of(&head), PANEL_OLD);
    head.heard_s = 10600;
    CHECK_EQ_I64(test, panel_news_of(&head), PANEL_EMPTY);
    head.heard_s = 10601;
    CHECK_EQ_I64(test, panel_news_of(&head), PANEL_NOT_KNOWN);
    head.heard_s = 0;
    CHECK_EQ_I64(test, panel_news_of(&head), PANEL_NOT_KNOWN);
}

static void t_the_sentence_counts(ctest_t *test) {
    panel_head head = says_head();
    CHECK_EQ_STR(test, says_sentence(&head), "6 entries wait for you");
    head.total = 1;
    CHECK_EQ_STR(test, says_sentence(&head), "1 entry waits for you");
    head.total = 0;
    CHECK_EQ_STR(test, says_sentence(&head), "Nothing waits for you");
    head.heard_s = 1;
    CHECK_EQ_STR(test, says_sentence(&head), "Not known yet what waits for you");
    head.total = 2;
    CHECK_EQ_STR(test, says_sentence(&head), "2 entries wait for you");
}

static void t_where_names_project_and_age(ctest_t *test) {
    panel_head head = says_head();
    CHECK_EQ_STR(test, says_where(&head), "Quince, figures from 3 min ago");
    head.heard_s = 7600;
    CHECK_EQ_STR(test, says_where(&head), "Quince, old: figures from 40 min ago");
    head.scope = PANEL_SCOPE_EVERY;
    head.heard_s = 10000;
    CHECK_EQ_STR(test, says_where(&head), "All projects, figures from under 1 min ago");
}

static void t_the_age_in_words(ctest_t *test) {
    CHECK_EQ_STR(test, says_age(0), "under 1 min");
    CHECK_EQ_STR(test, says_age(59), "under 1 min");
    CHECK_EQ_STR(test, says_age(60), "1 min");
    CHECK_EQ_STR(test, says_age(3599), "59 min");
    CHECK_EQ_STR(test, says_age(3600), "1 h");
    CHECK_EQ_STR(test, says_age(172799), "47 h");
    CHECK_EQ_STR(test, says_age(172800), "2 days");
}

static void t_a_head_is_sound_with_its_project(ctest_t *test) {
    panel_head head = says_head();
    CHECK(test, panel_sound(&head));
    head.scope = PANEL_SCOPE_EVERY;
    CHECK(test, !panel_sound(&head));
    head.project = (panel_project){0};
    CHECK(test, panel_sound(&head));
    head.scope = PANEL_SCOPE_ONE;
    CHECK(test, !panel_sound(&head));
    head = says_head();
    head.scope = PANEL_SCOPE_NOT_SAID;
    CHECK(test, !panel_sound(&head));
    head = says_head();
    head.good_for_s = 0;
    CHECK(test, !panel_sound(&head));
    head = says_head();
    head.now_s = 0;
    CHECK(test, !panel_sound(&head));
}

static void t_the_second_line(ctest_t *test) {
    const panel_project nobody = {0};
    panel_head head = says_head();
    panel_put_second(says_line(), &head.project, "run", 41);
    CHECK_EQ_STR(test, says_bytes, "Quince, run 41");
    panel_put_second(says_line(), &head.project, "disk", 0);
    CHECK_EQ_STR(test, says_bytes, "Quince, disk");
    panel_put_second(says_line(), &nobody, "", 9);
    CHECK_EQ_STR(test, says_bytes, "project not known");
}

static void t_words_are_cut_between_signs(ctest_t *test) {
    char text[SAYS_ROOM] = {0};
    memset(text, 'a', PANEL_WORDS_MOST);
    CHECK_EQ_U64(test, strlen(says_words(text)), PANEL_WORDS_MOST);
    CHECK(test, strcmp(says_words(text), text) == 0);
    memset(text, 'a', PANEL_WORDS_MOST + 1);
    CHECK_EQ_U64(test, strlen(says_words(text)), PANEL_WORDS_MOST);
    CHECK_EQ_STR(test, says_words(text) + PANEL_WORDS_MOST - 4, "a\xe2\x80\xa6");
    for (size_t place = 0; place < 100; place++) memcpy(text + 2 * place, "\xc3\xa9", 2);
    text[SAYS_ROOM - 2] = '\0';
    CHECK_EQ_U64(test, strlen(says_words(text)), 119);
    CHECK_EQ_STR(test, says_words(text) + 114, "\xc3\xa9\xe2\x80\xa6");
}

static void t_words_hide_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, says_words("a\nb\x7f\xff" "c\xe2\x80\xae" "d"), "a b ?c?d");
}

static void t_a_long_text_keeps_its_lines(ctest_t *test) {
    char room[8];
    memset(room, 'z', sizeof room);
    CHECK_EQ_U64(test, panel_text_set(room, 7, core_str_from_cstr("a\n\tb\xff\x01")), 6);
    CHECK_EQ_MEM(test, room, 8, "a\n\tb? zz", 8);
    CHECK_EQ_U64(test, panel_text_set(room, 4, core_str_from_cstr("abc\xc3\xa9")), 3);
    CHECK_EQ_U64(test, panel_text_set(room, 5, core_str_from_cstr("abc\xc3\xa9")), 5);
    CHECK_EQ_U64(test, panel_text_set(room, 0, core_str_from_cstr("a")), 0);
    CHECK_EQ_U64(test, panel_text_set(room, 4, (core_str_t){0}), 0);
}

static void t_a_project_has_number_and_name(ctest_t *test) {
    char text[SAYS_ROOM] = {0};
    panel_project project;
    CHECK(test, !panel_project_set(&project, 0, core_str_from_cstr("Quince")));
    CHECK(test, !panel_project_set(&project, 4, (core_str_t){0}));
    CHECK_EQ_U64(test, project.number, 0);
    memset(text, 'b', PANEL_PROJECT_MOST);
    CHECK(test, panel_project_set(&project, 4, core_str_from_cstr(text)));
    CHECK_EQ_U64(test, project.number, 4);
    CHECK_EQ_U64(test, panel_project_str(&project).len, PANEL_PROJECT_MOST);
    CHECK_EQ_STR(test, project.name, text);
}

CTEST_SUITE("panel_says",
            {"zeros_are_not_known", t_zeros_are_not_known},
            {"the_four_news", t_the_four_news},
            {"the_sentence_counts", t_the_sentence_counts},
            {"where_names_project_and_age", t_where_names_project_and_age},
            {"the_age_in_words", t_the_age_in_words},
            {"a_head_is_sound_with_its_project", t_a_head_is_sound_with_its_project},
            {"the_second_line", t_the_second_line},
            {"words_are_cut_between_signs", t_words_are_cut_between_signs},
            {"words_hide_nothing", t_words_hide_nothing},
            {"a_long_text_keeps_its_lines", t_a_long_text_keeps_its_lines},
            {"a_project_has_number_and_name", t_a_project_has_number_and_name})
