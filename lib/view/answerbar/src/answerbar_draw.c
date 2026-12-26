#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "lib/view/answerbar/src/answerbar_internal.h"

enum { DRAW_HALF = 4, DRAW_LOW = 15 };

typedef struct draw_row {
    json_writer_t writer;
    core_buf_t json;
    core_buf_t line;
} draw_row;

static core_str_t draw_str(const char *text) {
    return core_str_from_cstr(text);
}

static bool draw_begin(draw_row *row, answerbar_sheet *sheet) {
    return core_buf_init(&row->json, sheet->json, sizeof sheet->json) && json_w_init(&row->writer, &row->json) &&
           core_buf_init(&row->line, sheet->line, sizeof sheet->line);
}

static void draw_text(draw_row *row, const char *key) {
    json_w_key(&row->writer, draw_str(key));
    json_w_string(&row->writer, core_buf_str(&row->line));
    if (!core_buf_overflow(&row->line)) core_buf_truncate(&row->line, 0);
}

static void draw_item(draw_row *row, uint32_t name) {
    json_w_begin_object(&row->writer);
    core_buf_put_u64(&row->line, name);
    draw_text(row, "id");
}

static a2ui_view_rc_t draw_end(draw_row *row, answerbar_sheet *sheet, const char *path) {
    if (core_buf_overflow(&row->line) || !json_w_done(&row->writer)) return A2UI_VIEW_OVERFLOW;
    return a2ui_view_set_data_json(sheet->out, sheet->scratch, draw_str(path), core_buf_str(&row->json));
}

static void draw_shown(draw_row *row, const answerbar_bar *bar, uint32_t slot) {
    static const char signs[] = "0123456789abcdef";
    for (uint32_t index = 0; index < SCREENASKS_NUMBER_BYTES; index++) {
        uint32_t byte = bar->number.bytes[index];
        core_buf_put_char(&row->line, signs[byte >> DRAW_HALF]);
        core_buf_put_char(&row->line, signs[byte & DRAW_LOW]);
    }
    core_buf_put_char(&row->line, '.');
    core_buf_put_u64(&row->line, slot);
    core_buf_put_char(&row->line, '.');
    core_buf_put_u64(&row->line, bar->remarks);
}

static void draw_press(draw_row *row, const answerbar_bar *bar, uint32_t slot) {
    bool ready = bar->phase == ANSWERBAR_ASKING && answerbar_offers(bar, slot);
    json_w_key(&row->writer, draw_str("ready"));
    json_w_bool(&row->writer, ready);
    if (ready) draw_shown(row, bar, slot);
    draw_text(row, "shown");
}

static a2ui_view_rc_t draw_notice(const answerbar_bar *bar, answerbar_sheet *sheet) {
    draw_row row;
    if (!draw_begin(&row, sheet)) return A2UI_VIEW_BAD_ARG;
    json_w_begin_array(&row.writer);
    if (bar->notice != ANSWERBAR_NO_NOTICE) {
        draw_item(&row, bar->notice);
        core_buf_put_str(&row.line, answerbar_notice_words(bar->notice));
        draw_text(&row, "words");
        json_w_end_object(&row.writer);
    }
    json_w_end_array(&row.writer);
    return draw_end(&row, sheet, "/answerbar/notice");
}

static a2ui_view_rc_t draw_answer(const answerbar_bar *bar, const answerbar_decision *decision, uint32_t slot, answerbar_sheet *sheet) {
    static const char *const paths[ANSWERBAR_ANSWERS_MAX] = {"/answerbar/answer_1", "/answerbar/answer_2", "/answerbar/answer_3",
                                                             "/answerbar/answer_4", "/answerbar/answer_5"};
    draw_row row;
    if (!draw_begin(&row, sheet)) return A2UI_VIEW_BAD_ARG;
    json_w_begin_array(&row.writer);
    if (slot <= bar->count) {
        draw_item(&row, slot);
        answerbar_put_words(bar, decision, slot, &row.line);
        draw_text(&row, "words");
        answerbar_put_follows(&decision->answers[slot - 1], &row.line);
        draw_text(&row, "follows");
        draw_press(&row, bar, slot);
        json_w_end_object(&row.writer);
    }
    json_w_end_array(&row.writer);
    return draw_end(&row, sheet, paths[slot - 1]);
}

static a2ui_view_rc_t draw_main(const answerbar_bar *bar, const answerbar_decision *decision, answerbar_sheet *sheet) {
    draw_row row;
    if (!draw_begin(&row, sheet)) return A2UI_VIEW_BAD_ARG;
    json_w_begin_object(&row.writer);
    answerbar_put_main(bar, decision, &row.line);
    draw_text(&row, "words");
    answerbar_put_main_follows(bar, decision, &row.line);
    draw_text(&row, "follows");
    draw_press(&row, bar, answerbar_choice(bar));
    json_w_end_object(&row.writer);
    return draw_end(&row, sheet, "/answerbar/main");
}

static a2ui_view_rc_t draw_silence(const answerbar_bar *bar, const answerbar_decision *decision, answerbar_sheet *sheet) {
    draw_row row;
    if (!draw_begin(&row, sheet)) return A2UI_VIEW_BAD_ARG;
    answerbar_put_silence(bar, decision, &row.line);
    json_w_string(&row.writer, core_buf_str(&row.line));
    return draw_end(&row, sheet, "/answerbar/silence");
}

static a2ui_view_rc_t draw_data(const answerbar_bar *bar, const answerbar_decision *decision, answerbar_sheet *sheet) {
    a2ui_view_rc_t told = draw_notice(bar, sheet);
    for (uint32_t slot = 1; slot <= ANSWERBAR_ANSWERS_MAX && told == A2UI_VIEW_OK; slot++) told = draw_answer(bar, decision, slot, sheet);
    if (told == A2UI_VIEW_OK) told = draw_main(bar, decision, sheet);
    return told == A2UI_VIEW_OK ? draw_silence(bar, decision, sheet) : told;
}

static a2ui_view_rc_t draw_parts(answerbar_sheet *sheet) {
    const char *name = "";
    a2ui_view_rc_t told = A2UI_VIEW_OK;
    for (size_t index = 0; told == A2UI_VIEW_OK && answerbar_part_at(index) != NULL; index++) {
        const answerbar_part *part = answerbar_part_at(index);
        if (strcmp(name, part->name) != 0) told = a2ui_view_begin_component(sheet->out, draw_str(part->name), draw_str(part->type));
        name = part->name;
        if (told == A2UI_VIEW_OK) told = a2ui_view_prop_json(sheet->out, sheet->scratch, draw_str(part->key), draw_str(part->json));
    }
    return told;
}

static bool draw_fits(const answerbar_bar *bar, const answerbar_decision *decision) {
    uint8_t offer[SCREENASKS_HASH_BYTES];
    if (bar->phase == ANSWERBAR_EMPTY) return true;
    return decision != NULL && answerbar_offer_hash(decision, offer) && answerbar_same_hash(offer, bar->offer);
}

a2ui_view_rc_t answerbar_draw(const answerbar_bar *bar, const answerbar_decision *decision, answerbar_sheet *sheet) {
    if (!draw_fits(bar, decision)) return A2UI_VIEW_BAD_ARG;
    a2ui_view_rc_t told = draw_parts(sheet);
    return told == A2UI_VIEW_OK ? draw_data(bar, decision, sheet) : told;
}
