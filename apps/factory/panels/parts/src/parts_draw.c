#include "apps/factory/panels/parts/src/parts_internal.h"

enum { DRAW_CHILDREN = 2 * PARTS_NAME_ROOM, DRAW_FIGURE = 64, DRAW_PATH = 16, DRAW_PLAIN_PARTS = 2, DRAW_QUESTION_BUTTONS = 2 };

static const char draw_overlay[] = "\"io.github.simplesoftwareorg.jui.overlay.v1\"";

static void draw_two(panels_pen *pen, const char *part, const char *first, const char *second) {
    char names[PARTS_NAME_ROOM];
    char bytes[DRAW_CHILDREN];
    core_buf_t both;
    if (!core_buf_init(&both, bytes, sizeof bytes)) return;
    core_buf_put_str(&both, core_str_from_cstr(parts_name(pen, part, first, names)));
    core_buf_put_char(&both, ' ');
    core_buf_put_str(&both, core_str_from_cstr(parts_name(pen, part, second, names)));
    panels_children(pen, core_buf_cstr(&both));
}

static uint32_t draw_plain(panels_pen *pen, const panel_row *row, const panel_head *head) {
    char bytes[PANEL_WHERE_MOST];
    core_buf_t line;
    CORE_BUF_START(&line, bytes);
    panels_children(pen, panel_news_of(head) == PANEL_THERE ? "" : "head_says");
    panel_put_sentence(&line, row, head);
    parts_words(pen, "head_says", core_buf_str(&line), "");
    return DRAW_PLAIN_PARTS;
}

uint32_t parts_head(panels_pen *pen, const panel_row *row, const panel_head *head) {
    char bytes[PANEL_WHERE_MOST];
    core_buf_t line;
    if (row == NULL || !panel_sound(head) || !core_buf_init(&line, bytes, sizeof bytes)) return parts_fail(pen);
    panels_part(pen, "head", "Column");
    if (head->plain) return draw_plain(pen, row, head);
    panels_children(pen, "head_says head_where");
    panel_put_sentence(&line, row, head);
    parts_words(pen, "head_says", core_buf_str(&line), "");
    panels_prop(pen, "juiStrong", "true");
    core_buf_truncate(&line, 0);
    panel_put_where(&line, head);
    parts_words(pen, "head_where", core_buf_str(&line), "caption");
    panels_text(pen, "juiTone", core_str_from_cstr("quiet"));
    return PARTS_HEAD;
}

uint32_t parts_pair(panels_pen *pen, const char *part, const char *name, core_str_t value) {
    char names[PARTS_NAME_ROOM];
    panels_part(pen, part, "Row");
    draw_two(pen, part, "_n", "_v");
    panels_text(pen, "justify", core_str_from_cstr("spaceBetween"));
    parts_words(pen, parts_name(pen, part, "_n", names), core_str_from_cstr(name), "caption");
    parts_words(pen, parts_name(pen, part, "_v", names), value, "");
    return PARTS_PAIR;
}

uint32_t parts_figure(panels_pen *pen, const char *part, const char *name, const parts_figure_of *figure) {
    char bytes[DRAW_FIGURE];
    core_buf_t line;
    if (figure->one == NULL || figure->many == NULL || figure->one[0] == '\0' || figure->many[0] == '\0') return parts_fail(pen);
    if (!core_buf_init(&line, bytes, sizeof bytes)) return parts_fail(pen);
    if (figure->known) {
        core_buf_put_u64(&line, figure->number);
        core_buf_put_char(&line, ' ');
        core_buf_put_str(&line, core_str_from_cstr(figure->number == 1 ? figure->one : figure->many));
    } else {
        core_buf_put_str(&line, core_str_from_cstr("not known"));
    }
    if (core_buf_overflow(&line)) return parts_fail(pen);
    return parts_pair(pen, part, name, core_buf_str(&line));
}

uint32_t parts_button(panels_pen *pen, const char *part, const parts_button_of *button) {
    char names[PARTS_NAME_ROOM];
    panels_part(pen, part, "Button");
    panels_child(pen, parts_name(pen, part, "_t", names));
    parts_action(pen, &button->press, false);
    if (button->weight != PARTS_CALM) panels_text(pen, "variant", core_str_from_cstr("primary"));
    if (button->weight == PARTS_DESTROYS) panels_text(pen, "juiTone", core_str_from_cstr("error"));
    parts_words(pen, names, core_str_from_cstr(button->words), "");
    return PARTS_BUTTON;
}

static void draw_open(panels_pen *pen, const parts_question_of *question) {
    char bytes[DRAW_PATH];
    core_buf_t path;
    if (!core_buf_init(&path, bytes, sizeof bytes)) return;
    core_buf_put_str(&path, core_str_from_cstr("ask"));
    core_buf_put_u64(&path, question->number);
    parts_path(pen, "open", bytes);
    panels_data(pen, bytes, core_str_from_cstr(question->open ? "true" : "false"));
}

uint32_t parts_question(panels_pen *pen, const parts_question_of *question) {
    if (question->happens.len == 0 || question->stays.len == 0) return parts_fail(pen);
    panels_part(pen, "ask", "Dialog");
    panels_prop(pen, "@catalogId", draw_overlay);
    panels_text(pen, "title", core_str_from_cstr(question->title));
    panels_children(pen, "ask_words ask_no ask_yes");
    draw_open(pen, question);
    panels_part(pen, "ask_words", "Column");
    panels_children(pen, "ask_happens ask_stays");
    parts_words(pen, "ask_happens", question->happens, "");
    parts_words(pen, "ask_stays", question->stays, "caption");
    return PARTS_QUESTION - DRAW_QUESTION_BUTTONS * PARTS_BUTTON + parts_button(pen, "ask_no", &question->leave) +
           parts_button(pen, "ask_yes", &question->agree);
}
