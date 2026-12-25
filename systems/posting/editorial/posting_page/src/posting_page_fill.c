#include "systems/posting/editorial/posting_page/src/posting_page_internal.h"

static bool posting_page_row_fits(const rows *builder, const posting_columns_waiting *built, uint32_t reserve) {
    rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
    posting_columns_put_waiting(&measure, built);
    if (measure.overflow || reserve > ROWS_TAIL_MAX) return false;
    if (measure.used > ROWS_TAIL_MAX - reserve) return false;
    return builder->used <= ROWS_TAIL_MAX - reserve - measure.used;
}

void posting_page_fill_wait(rows *builder, const void *subject) {
    const posting_page_wait_source *src = subject;
    posting_page_room *room = src->room;
    uint32_t written = 0u;
    for (uint32_t index = 0u; index < src->chosen_count; index++) {
        posting_view_buf text_buf = {.data = room->row_text, .cap = room->row_text_cap, .parts = room->parts};
        posting_columns_waiting built;
        uint32_t reserve = src->total > src->offset + index + 1u ? POSTING_PAGE_REST_BYTES : 0u;
        posting_page_gather_and_build(src, index, &text_buf, &built);
        if (!posting_page_row_fits(builder, &built, reserve)) break;
        posting_columns_put_waiting(builder, &built);
        written += 1u;
    }
    if (src->total > src->offset + written) {
        rows_rest(builder, POSTING_COLUMNS_SHAPE_WAITING, src->total - src->offset - written);
    }
}

uint32_t posting_page_measure_show(const posting_columns_show *show) {
    rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
    posting_columns_put_show(&measure, show);
    return measure.overflow ? ROWS_TAIL_MAX + 1u : measure.used;
}

static bool posting_page_note_fits(uint32_t used, const posting_columns_note *note, uint32_t reserve) {
    rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
    posting_columns_put_note(&measure, note);
    if (measure.overflow || reserve > ROWS_TAIL_MAX || measure.used > ROWS_TAIL_MAX - reserve) {
        return false;
    }
    return used <= ROWS_TAIL_MAX - reserve - measure.used;
}

static uint32_t posting_page_count_notes_fit(uint32_t used, const posting_page_show_work *work,
                                             uint32_t note_count, uint32_t reserve) {
    uint32_t fit = 0u;
    for (uint32_t index = 0u; index < note_count; index++) {
        rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
        if (!posting_page_note_fits(used, &work->notes[index], reserve)) {
            break;
        }
        posting_columns_put_note(&measure, &work->notes[index]);
        used += measure.used;
        fit += 1u;
    }
    return fit;
}

static uint32_t posting_page_count_pics_fit(uint32_t *used, const posting_page_show_work *work,
                                            uint32_t pic_count, uint32_t reserve) {
    uint32_t fit = 0u;
    for (uint32_t slot = 0u; slot < pic_count; slot++) {
        rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
        posting_columns_put_picture(&measure, &work->pics[slot]);
        if (measure.overflow || reserve > ROWS_TAIL_MAX || measure.used > ROWS_TAIL_MAX - reserve) {
            break;
        }
        if (*used > ROWS_TAIL_MAX - reserve - measure.used) {
            break;
        }
        *used += measure.used;
        fit += 1u;
    }
    return fit;
}

static uint32_t posting_page_count_places_fit(uint32_t *used, const posting_page_show_work *work,
                                              uint32_t place_count, uint32_t place_total) {
    uint32_t fit = 0u;
    for (uint32_t index = 0u; index < place_count; index++) {
        rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
        uint32_t reserve = place_total > index + 1u ? POSTING_PAGE_REST_BYTES : 0u;
        posting_columns_put_place(&measure, &work->places[index]);
        if (measure.overflow || reserve > ROWS_TAIL_MAX || measure.used > ROWS_TAIL_MAX - reserve) {
            break;
        }
        if (*used > ROWS_TAIL_MAX - reserve - measure.used) {
            break;
        }
        *used += measure.used;
        fit += 1u;
    }
    return fit;
}

typedef struct posting_page_fill_plan {
    uint32_t pic_count;
    uint32_t notes_fit;
    uint32_t pics_fit;
    uint32_t places_fit;
    uint32_t note_count;
    uint32_t used;
    uint8_t note_overflow;
    uint8_t reserved[7];
} posting_page_fill_plan;

static void posting_page_run_said(const posting_page_show_source *src, const posting_columns_show *built,
                                  posting_page_fill_plan *plan) {
    posting_page_show_work *work = src->room->work;
    uint32_t rest = src->room->place_total > plan->places_fit ? src->room->place_total - plan->places_fit : 0u;
    posting_page_said_context ctx = {
        .show = built, .pictures = work->pics, .places = work->places, .place_says_ok = work->place_says_ok,
        .event_id = src->input->base.event_id, .picture_written = plan->pics_fit,
        .place_written = plan->places_fit, .place_rest = rest};
    posting_page_said_out out = {
        .notes = work->notes, .note_ids = work->note_ids[0],
        .note_id_cap = POSTING_PAGE_NOTE_ID_BYTES, .note_cap = POSTING_PAGE_NOTES_MAX};
    posting_page_said_walk(src->sheet, &ctx, &out);
    plan->note_overflow = out.overflow;
    plan->note_count = out.note_count;
}

static void posting_page_fit_notes_with_unread(const posting_page_show_source *src, posting_columns_show *built,
                                               posting_page_fill_plan *plan) {
    uint32_t reserve = src->room->place_total > 0u ? POSTING_PAGE_REST_BYTES : 0u;
    uint32_t used = posting_page_measure_show(built);
    uint32_t fit = posting_page_count_notes_fit(used, src->room->work, plan->note_count, reserve);
    if (plan->note_overflow != 0u || fit < plan->note_count) {
        built->unread |= POSTING_COLUMNS_UNREAD_SENTENCE;
        used = posting_page_measure_show(built);
        fit = posting_page_count_notes_fit(used, src->room->work, plan->note_count, reserve);
    }
    for (uint32_t index = 0u; index < fit; index++) {
        rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
        posting_columns_put_note(&measure, &src->room->work->notes[index]);
        used += measure.used;
    }
    plan->used = used;
    plan->notes_fit = fit;
}

static void posting_page_measure_plan(const posting_page_show_source *src, posting_columns_show *built,
                                      posting_page_fill_plan *plan) {
    uint32_t reserve = src->room->place_total > 0u ? POSTING_PAGE_REST_BYTES : 0u;
    plan->pics_fit = plan->pic_count;
    plan->places_fit = src->room->place_count;
    posting_page_run_said(src, built, plan);
    posting_page_fit_notes_with_unread(src, built, plan);
    plan->pics_fit = posting_page_count_pics_fit(&plan->used, src->room->work, plan->pic_count, reserve);
    plan->places_fit = posting_page_count_places_fit(&plan->used, src->room->work, src->room->place_count,
                                                     src->room->place_total);
    if (plan->pics_fit < plan->pic_count || plan->places_fit < src->room->place_count) {
        uint32_t told_pics = plan->pics_fit;
        uint32_t told_places = plan->places_fit;
        built->unread |= POSTING_COLUMNS_UNREAD_SENTENCE;
        posting_page_run_said(src, built, plan);
        posting_page_fit_notes_with_unread(src, built, plan);
        plan->pics_fit = posting_page_count_pics_fit(&plan->used, src->room->work, told_pics, reserve);
        plan->places_fit = posting_page_count_places_fit(&plan->used, src->room->work, told_places,
                                                         src->room->place_total);
    }
}

static void posting_page_emit_full_show(rows *builder, const posting_page_show_source *src,
                                        const posting_columns_show *built, const posting_page_fill_plan *plan) {
    const posting_page_show_work *work = src->room->work;
    posting_columns_put_show(builder, built);
    for (uint32_t index = 0u; index < plan->notes_fit; index++) {
        posting_columns_put_note(builder, &work->notes[index]);
    }
    for (uint32_t slot = 0u; slot < plan->pics_fit; slot++) {
        posting_columns_put_picture(builder, &work->pics[slot]);
    }
    for (uint32_t index = 0u; index < plan->places_fit; index++) {
        posting_columns_put_place(builder, &work->places[index]);
    }
    if (src->room->place_total > plan->places_fit) {
        rows_rest(builder, POSTING_COLUMNS_SHAPE_PLACE, src->room->place_total - plan->places_fit);
    }
}

static void posting_page_fill_show_with_work(rows *builder, const posting_page_show_source *src) {
    posting_page_show_work *work = src->room->work;
    posting_page_fill_plan plan = {0};
    posting_page_build_show(src->input, src->sheet, src->room, &work->show);
    if (posting_page_measure_show(&work->show) > ROWS_TAIL_MAX) {
        work->show.text = (core_str_t){NULL, 0u};
        work->show.unread |= POSTING_COLUMNS_UNREAD_TEXT;
    }
    posting_page_build_show_places(src->input, src->sheet, src->room);
    posting_page_build_show_pics(src->input, src->room, work->pics, &plan.pic_count);
    posting_page_measure_plan(src, &work->show, &plan);
    posting_page_emit_full_show(builder, src, &work->show, &plan);
}

void posting_page_fill_show(rows *builder, const void *subject) {
    const posting_page_show_source *src = subject;
    if (builder == NULL || src == NULL || src->input == NULL || src->sheet == NULL || src->room == NULL) return;
    if (src->room->work == NULL) {
        posting_page_fill_show_no_work(builder, src);
        return;
    }
    posting_page_fill_show_with_work(builder, src);
}
