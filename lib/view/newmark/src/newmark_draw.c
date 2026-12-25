#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "lib/view/newmark/src/newmark_internal.h"

typedef struct draw_row {
    json_writer_t writer;
    core_buf_t json;
    core_buf_t line;
} draw_row;

static core_str_t draw_str(const char *text) {
    return core_str_from_cstr(text);
}

static bool draw_begin(draw_row *row, newmark_sheet *sheet) {
    return core_buf_init(&row->json, sheet->json, sizeof sheet->json) && json_w_init(&row->writer, &row->json) &&
           core_buf_init(&row->line, sheet->line, sizeof sheet->line);
}

static void draw_text(draw_row *row, const char *key) {
    json_w_key(&row->writer, draw_str(key));
    json_w_string(&row->writer, core_buf_str(&row->line));
    if (!core_buf_overflow(&row->line)) core_buf_truncate(&row->line, 0);
}

static void draw_question(draw_row *row, const newmark_change *change) {
    core_buf_put_u64(&row->line, change->question);
    draw_text(row, "question");
}

static a2ui_view_rc_t draw_end(draw_row *row, newmark_sheet *sheet, const char *path) {
    json_w_end_array(&row->writer);
    if (core_buf_overflow(&row->line) || !json_w_done(&row->writer)) return A2UI_VIEW_OVERFLOW;
    return a2ui_view_set_data_json(sheet->out, sheet->scratch, draw_str(path), core_buf_str(&row->json));
}

static void draw_too_long(draw_row *row) {
    json_w_begin_object(&row->writer);
    newmark_put(&row->line, "This remark is too long, so it was not added. Please make it shorter.");
    draw_text(row, "words");
    json_w_end_object(&row->writer);
}

static void draw_news_words(const newmark_change *change, const newmark_view *view, core_buf_t *line) {
    static const char *const words[] = {
        [NEWMARK_WAITS] = "",
        [NEWMARK_FURTHER] = "Goes to more people: ",
        [NEWMARK_TAKEN_BACK] = "Off for you again: ",
        [NEWMARK_STOPPED] = "Taken back by itself: ",
    };
    newmark_put(line, view->late == change->question ? "Already answered: " : words[change->state]);
    core_buf_put_str(line, change->says);
}

static a2ui_view_rc_t draw_news(const newmark_marks *marks, const newmark_view *view, newmark_sheet *sheet) {
    draw_row row;
    const newmark_change *change = newmark_mine(marks, 0);
    if (!draw_begin(&row, sheet)) return A2UI_VIEW_BAD_ARG;
    json_w_begin_array(&row.writer);
    for (uint32_t number = 1; change != NULL; number++) {
        if (change->state != NEWMARK_WAITS) {
            json_w_begin_object(&row.writer);
            draw_news_words(change, view, &row.line);
            draw_text(&row, "words");
            json_w_end_object(&row.writer);
        }
        change = newmark_mine(marks, number);
    }
    if (view->too_long) draw_too_long(&row);
    return draw_end(&row, sheet, "/newmark/news");
}

static void draw_one_line(draw_row *row, const newmark_marks *marks, const newmark_change *change) {
    json_w_begin_object(&row->writer);
    draw_question(row, change);
    newmark_put(&row->line, "New for you: ");
    core_buf_put_str(&row->line, change->says);
    draw_text(row, "words");
    json_w_key(&row->writer, draw_str("ready"));
    json_w_bool(&row->writer, !marks->busy);
    json_w_end_object(&row->writer);
}

static a2ui_view_rc_t draw_lines(const newmark_marks *marks, newmark_sheet *sheet) {
    draw_row row;
    const newmark_change *change = newmark_mine(marks, 0);
    if (!draw_begin(&row, sheet)) return A2UI_VIEW_BAD_ARG;
    json_w_begin_array(&row.writer);
    for (uint32_t number = 1; change != NULL; number++) {
        if (change->state == NEWMARK_WAITS && !newmark_in_sight(marks, change)) draw_one_line(&row, marks, change);
        change = newmark_mine(marks, number);
    }
    return draw_end(&row, sheet, "/newmark/lines");
}

static void draw_link(draw_row *row, const newmark_change *change, newmark_answered answer) {
    json_w_begin_object(&row->writer);
    newmark_put(&row->line, answer == NEWMARK_MORE ? newmark_more_words : newmark_back_words);
    draw_text(row, "words");
    if (answer == NEWMARK_MORE) newmark_put_reach(change, &row->line);
    if (answer == NEWMARK_BACK) newmark_put(&row->line, newmark_back_follows);
    draw_text(row, "follows");
    newmark_put_link(change, answer, &row->line);
    draw_text(row, "url");
    json_w_end_object(&row->writer);
}

static void draw_answers(draw_row *row, const newmark_change *change) {
    bool here = change->elsewhere.len == 0;
    json_w_key(&row->writer, draw_str("links"));
    json_w_begin_array(&row->writer);
    if (!here && newmark_reach_known(change)) draw_link(row, change, NEWMARK_MORE);
    if (!here) draw_link(row, change, NEWMARK_BACK);
    json_w_end_array(&row->writer);
    json_w_key(&row->writer, draw_str("remark"));
    json_w_begin_array(&row->writer);
    if (here) {
        json_w_begin_object(&row->writer);
        draw_question(row, change);
        json_w_end_object(&row->writer);
    }
    json_w_end_array(&row->writer);
}

static a2ui_view_rc_t draw_card(const newmark_change *change, newmark_sheet *sheet) {
    draw_row row;
    if (!draw_begin(&row, sheet)) return A2UI_VIEW_BAD_ARG;
    json_w_begin_array(&row.writer);
    if (change != NULL) {
        json_w_begin_object(&row.writer);
        core_buf_put_str(&row.line, change->says);
        draw_text(&row, "says");
        draw_question(&row, change);
        draw_answers(&row, change);
        json_w_end_object(&row.writer);
    }
    return draw_end(&row, sheet, "/newmark/card");
}

static a2ui_view_rc_t draw_remark(const newmark_view *view, newmark_sheet *sheet) {
    draw_row row;
    if (!draw_begin(&row, sheet)) return A2UI_VIEW_BAD_ARG;
    json_w_string(&row.writer, (core_str_t){.ptr = view->remark, .len = view->remark_bytes});
    if (!json_w_done(&row.writer)) return A2UI_VIEW_OVERFLOW;
    return a2ui_view_set_data_json(sheet->out, sheet->scratch, draw_str("/newmark/remark"), core_buf_str(&row.json));
}

static a2ui_view_rc_t draw_parts(newmark_sheet *sheet) {
    const char *name = "";
    a2ui_view_rc_t told = A2UI_VIEW_OK;
    for (uint32_t index = 0; told == A2UI_VIEW_OK && index < newmark_part_count; index++) {
        const newmark_part *part = &newmark_parts[index];
        if (strcmp(name, part->name) != 0) told = a2ui_view_begin_component(sheet->out, draw_str(part->name), draw_str(part->type));
        name = part->name;
        if (told == A2UI_VIEW_OK) told = a2ui_view_prop_json(sheet->out, sheet->scratch, draw_str(part->key), draw_str(part->json));
    }
    return told;
}

a2ui_view_rc_t newmark_line(const newmark_marks *marks, const newmark_view *view, newmark_sheet *sheet) {
    const newmark_change *open = newmark_find(marks, view->open);
    a2ui_view_rc_t told = A2UI_VIEW_OK;
    if (!newmark_any(marks)) return A2UI_VIEW_OK;
    if (open != NULL && (open->state != NEWMARK_WAITS || marks->busy)) open = NULL;
    told = draw_parts(sheet);
    if (told == A2UI_VIEW_OK) told = draw_news(marks, view, sheet);
    if (told == A2UI_VIEW_OK) told = draw_lines(marks, sheet);
    if (told == A2UI_VIEW_OK) told = draw_card(open, sheet);
    return told == A2UI_VIEW_OK ? draw_remark(view, sheet) : told;
}
