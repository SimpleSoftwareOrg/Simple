#include <string.h>

#include "apps/factory/panels/panel/tests/panel_kit.h"
#include "apps/factory/panels/parts/parts.h"
#include "ctest/ctest.h"

enum { DRAW_FRAME = 2 };

typedef struct draw_sample {
    parts_rows list;
    parts_figure_of figure;
    parts_question_of question;
    panel_words title;
    panel_project project;
    uint8_t state;
    bool no_note;
    uint8_t reserved[2];
} draw_sample;

static draw_sample draw_now;
static uint32_t draw_parts;

static core_str_t draw_str(const char *words) {
    return core_str_from_cstr(words);
}

static void draw_fill(const void *facts, uint32_t index, parts_row *row, core_buf_t *note) {
    const draw_sample *sample = facts;
    row->key = 40 + index;
    row->title = panel_words_str(&sample->title);
    row->state = sample->state;
    if (!sample->no_note) panel_put_second(note, &sample->project, "run", row->key);
}

static bool draw_shows(panels_draw_fn draw, uint16_t parts_max) {
    const panel_kit_panel panel = {.name = "decision", .draw = draw, .parts_max = parts_max};
    return panel_kit_draws(&panel, &draw_now);
}

static uint32_t draw_list(panels_pen *pen, const void *facts) {
    const draw_sample *sample = facts;
    panels_part(pen, "", "Column");
    panels_children(pen, "rows more");
    draw_parts = 1 + parts_list(pen, &sample->list);
    return draw_parts;
}

static uint32_t draw_figure(panels_pen *pen, const void *facts) {
    const draw_sample *sample = facts;
    panels_part(pen, "", "Column");
    panels_children(pen, "files");
    draw_parts = 1 + parts_figure(pen, "files", "Files", &sample->figure);
    return draw_parts;
}

static uint32_t draw_question(panels_pen *pen, const void *facts) {
    const draw_sample *sample = facts;
    panels_part(pen, "", "Column");
    panels_children(pen, "ask");
    draw_parts = 1 + parts_question(pen, &sample->question);
    return draw_parts;
}

static void draw_begin(void) {
    static const parts_value run[] = {{.name = "run", .text = {.ptr = "41", .len = 2}}};
    draw_now = (draw_sample){.list = {.fill = draw_fill, .open = "open", .count = 2, .total = 2},
                             .figure = {.one = "file", .many = "files", .number = 3, .known = true},
                             .state = PANEL_IS_NEEDS_YOU};
    draw_now.list.facts = &draw_now;
    draw_now.question = (parts_question_of){.title = "Discard run 41?", .happens = draw_str("The change is thrown away."),
                                            .stays = draw_str("The log stays."), .leave = {.words = "Leave it", .press = {.word = "leave"}},
                                            .agree = {.words = "Discard", .press = {.word = "discard", .values = run, .count = 1}, .weight = PARTS_DESTROYS},
                                            .number = 3, .open = true};
    panel_words_set(&draw_now.title, draw_str("Count the rows"));
    (void)panel_project_set(&draw_now.project, 2, draw_str("Quince"));
}

static void t_a_colour_has_one_meaning(ctest_t *test) {
    static const char *const tones[PANEL_STATES] = {"quiet", "", "quiet", "quiet", "warning", "error", "error", "", "", "success", "", ""};
    for (uint32_t state = 0; state < PANEL_STATES; state++) {
        CHECK_EQ_STR(test, parts_look_of((uint8_t)state)->tone, tones[state]);
        CHECK(test, strlen(parts_look_of((uint8_t)state)->word) > 0);
        for (uint32_t other = 0; other < state; other++) {
            CHECK(test, strcmp(parts_look_of((uint8_t)state)->word, parts_look_of((uint8_t)other)->word) != 0);
        }
    }
    CHECK(test, parts_look_of(PANEL_STATES) == parts_look_of(PANEL_IS_UNKNOWN));
}

static void t_a_row_names_its_project_and_state(ctest_t *test) {
    draw_begin();
    CHECK(test, draw_shows(draw_list, DRAW_FRAME + PARTS_LIST));
    CHECK_EQ_STR(test, panel_kit_data("/decisionC/rows"),
                 "[{\"id\":\"40\",\"title\":\"Count the rows\",\"note\":\"Quince, run 40\",\"state\":\"Needs you\",\"tone\":\"warning\"},"
                 "{\"id\":\"41\",\"title\":\"Count the rows\",\"note\":\"Quince, run 41\",\"state\":\"Needs you\",\"tone\":\"warning\"}]");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_row", "action"),
                 "{\"event\":{\"name\":\"decision.open\",\"context\":{\"row\":{\"@path\":\"id\"}}}}");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_more", "text"), "\"\"");
}

static void t_what_does_not_fit_is_counted(ctest_t *test) {
    draw_begin();
    draw_now.list.count = PANEL_LIST_MOST;
    draw_now.list.total = PANEL_LIST_MOST + 9;
    CHECK(test, draw_shows(draw_list, DRAW_FRAME + PARTS_LIST));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_more", "text"), "\"9 more\"");
    CHECK_EQ_U64(test, draw_parts, 1 + PARTS_LIST - PARTS_LIST_SAYS * PANEL_LIST_MOST);
    draw_now.list.says = true;
    CHECK(test, draw_shows(draw_list, DRAW_FRAME + PARTS_LIST));
    CHECK_EQ_U64(test, draw_parts, 1 + PARTS_LIST);
    draw_now.list.count++;
    CHECK(test, !draw_shows(draw_list, 200));
    draw_begin();
    draw_now.list.total = 1;
    CHECK(test, !draw_shows(draw_list, DRAW_FRAME + PARTS_LIST));
}

static void t_a_plain_row_has_the_whole_width(ctest_t *test) {
    draw_begin();
    draw_now.list.plain = true;
    draw_now.list.says = true;
    CHECK(test, draw_shows(draw_list, DRAW_FRAME + PARTS_LIST));
    CHECK(test, strstr(panel_kit_data("/decisionC/rows"), "state") == NULL);
    CHECK(test, strstr(panel_kit_data("/decisionC/rows"), "\"says\":\"\"") != NULL);
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_rows", "juiRows"), "true");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_row", "child"), "\"decisionC_row_in\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_row_in", "children"), "[\"decisionC_row_words\"]");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_row_words", "weight"), "1");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_row_words", "children"), "[\"decisionC_row_title\",\"decisionC_row_says\",\"decisionC_row_note\"]");
}

static void t_a_list_without_rows(ctest_t *test) {
    draw_begin();
    draw_now.list.count = 0;
    draw_now.list.total = 0;
    CHECK(test, draw_shows(draw_list, DRAW_FRAME + PARTS_LIST));
    CHECK_EQ_STR(test, panel_kit_data("/decisionC/rows"), "[]");
    CHECK_EQ_U64(test, draw_parts, 1 + PARTS_LIST_FRAME);
}

static void t_a_row_without_a_title_is_drawn(ctest_t *test) {
    draw_begin();
    panel_words_set(&draw_now.title, (core_str_t){0});
    CHECK(test, draw_shows(draw_list, DRAW_FRAME + PARTS_LIST));
    CHECK(test, strstr(panel_kit_data("/decisionC/rows"), "\"title\":\"No title\"") != NULL);
}

static void t_a_row_without_a_second_line_is_refused(ctest_t *test) {
    draw_begin();
    draw_now.no_note = true;
    CHECK(test, !draw_shows(draw_list, DRAW_FRAME + PARTS_LIST));
}

static void t_a_figure_has_a_unit(ctest_t *test) {
    draw_begin();
    CHECK(test, draw_shows(draw_figure, DRAW_FRAME + PARTS_PAIR));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_files_v", "text"), "\"3 files\"");
    draw_now.figure.number = 1;
    CHECK(test, draw_shows(draw_figure, DRAW_FRAME + PARTS_PAIR));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_files_v", "text"), "\"1 file\"");
    draw_now.figure.known = false;
    draw_now.figure.number = 0;
    CHECK(test, draw_shows(draw_figure, DRAW_FRAME + PARTS_PAIR));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_files_v", "text"), "\"not known\"");
    draw_now.figure.many = "";
    CHECK(test, !draw_shows(draw_figure, DRAW_FRAME + PARTS_PAIR));
    draw_now.figure.many = "files";
    draw_now.figure.one = "";
    CHECK(test, !draw_shows(draw_figure, DRAW_FRAME + PARTS_PAIR));
}

static void t_enter_alone_never_does_it(ctest_t *test) {
    draw_begin();
    CHECK(test, draw_shows(draw_question, DRAW_FRAME + PARTS_QUESTION));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask", "children"), "[\"decisionC_ask_words\",\"decisionC_ask_no\",\"decisionC_ask_yes\"]");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_no", "action"), "{\"event\":{\"name\":\"decision.leave\",\"context\":{}}}");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_yes", "action"),
                 "{\"event\":{\"name\":\"decision.discard\",\"context\":{\"run\":\"41\"}}}");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_yes", "juiTone"), "\"error\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_no", "juiTone"), "none");
}

static void t_a_question_opens_anew_with_its_number(ctest_t *test) {
    draw_begin();
    CHECK(test, draw_shows(draw_question, DRAW_FRAME + PARTS_QUESTION));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask", "open"), "{\"@path\":\"/decisionC/ask3\"}");
    CHECK_EQ_STR(test, panel_kit_data("/decisionC/ask3"), "true");
    draw_now.question.number = 4;
    draw_now.question.open = false;
    CHECK(test, draw_shows(draw_question, DRAW_FRAME + PARTS_QUESTION));
    CHECK_EQ_STR(test, panel_kit_data("/decisionC/ask4"), "false");
    draw_now.question.stays = (core_str_t){0};
    CHECK(test, !draw_shows(draw_question, DRAW_FRAME + PARTS_QUESTION));
    draw_now.question.stays = draw_str("The log stays.");
    draw_now.question.happens = (core_str_t){0};
    CHECK(test, !draw_shows(draw_question, DRAW_FRAME + PARTS_QUESTION));
}

static void t_the_cost_in_the_header_is_true(ctest_t *test) {
    draw_begin();
    CHECK(test, draw_shows(draw_question, DRAW_FRAME + PARTS_QUESTION));
    CHECK_EQ_U64(test, draw_parts, 1 + PARTS_QUESTION);
    CHECK(test, !draw_shows(draw_question, 1 + PARTS_QUESTION));
    CHECK(test, draw_shows(draw_figure, DRAW_FRAME + PARTS_PAIR));
    CHECK_EQ_U64(test, draw_parts, 1 + PARTS_PAIR);
}

static void t_a_press_has_four_values_at_most(ctest_t *test) {
    static const parts_value many[] = {{.name = "a"}, {.name = "b"}, {.name = "c"}, {.name = "d"}, {.name = "e"}};
    draw_begin();
    draw_now.question.agree.press.values = many;
    draw_now.question.agree.press.count = PARTS_VALUES_MOST;
    CHECK(test, draw_shows(draw_question, DRAW_FRAME + PARTS_QUESTION));
    draw_now.question.agree.press.count = PARTS_VALUES_MOST + 1;
    CHECK(test, !draw_shows(draw_question, DRAW_FRAME + PARTS_QUESTION));
}

CTEST_SUITE("parts_draw",
            {"a_colour_has_one_meaning", t_a_colour_has_one_meaning},
            {"a_row_names_its_project_and_state", t_a_row_names_its_project_and_state},
            {"what_does_not_fit_is_counted", t_what_does_not_fit_is_counted},
            {"a_plain_row_has_the_whole_width", t_a_plain_row_has_the_whole_width},
            {"a_list_without_rows", t_a_list_without_rows},
            {"a_row_without_a_title_is_drawn", t_a_row_without_a_title_is_drawn},
            {"a_row_without_a_second_line_is_refused", t_a_row_without_a_second_line_is_refused},
            {"a_figure_has_a_unit", t_a_figure_has_a_unit},
            {"enter_alone_never_does_it", t_enter_alone_never_does_it},
            {"a_question_opens_anew_with_its_number", t_a_question_opens_anew_with_its_number},
            {"the_cost_in_the_header_is_true", t_the_cost_in_the_header_is_true},
            {"a_press_has_four_values_at_most", t_a_press_has_four_values_at_most})
