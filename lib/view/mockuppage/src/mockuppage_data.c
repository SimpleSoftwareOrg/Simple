#include "lib/view/mockuppage/src/mockuppage_internal.h"

enum { COMPARED_VARIANTS_LEAST = 2 };

enum { DATA_VIEW_BYTES = 24 };

static const char data_shown[] = " (shown)";

static void data_text(mockuppage_pen *pen, const char *key, core_str_t text) {
    json_w_key(&pen->writer, mockuppage_str(key));
    json_w_string(&pen->writer, text);
}

static bool data_words(mockuppage_pen *pen, core_buf_t *words) {
    return core_buf_init(words, pen->page->sheet->words, MOCKUPPAGE_LINE_BYTES);
}

static void data_plain(mockuppage_pen *pen, const char *path, core_str_t text, size_t most) {
    core_buf_t clean;
    json_writer_t *writer = mockuppage_open_json(pen);
    if (!core_buf_init(&clean, pen->page->sheet->clean, MOCKUPPAGE_LINE_BYTES)) return;
    mockuppage_clean(&clean, text, most);
    json_w_string(writer, core_buf_str(&clean));
    mockuppage_set_data(pen, mockuppage_str(path));
}

static void data_view(mockuppage_pen *pen, const core_buf_t *words, const char *verb, uint32_t number) {
    char bytes[DATA_VIEW_BYTES];
    core_buf_t view;
    if (!core_buf_init(&view, bytes, sizeof bytes)) return;
    core_buf_put_str(&view, mockuppage_str(verb));
    if (number != UINT32_MAX) core_buf_put_u64(&view, number);
    json_w_begin_object(&pen->writer);
    data_text(pen, "words", core_buf_str(words));
    data_text(pen, "view", core_buf_str(&view));
    json_w_end_object(&pen->writer);
}

static void data_pair(mockuppage_pen *pen, uint32_t variant) {
    const mockuppage_state *state = pen->page->state;
    uint32_t partner = mockuppage_partner(pen->page->eyes.set, variant);
    core_buf_t words;
    if (!mockuppage_has_pair(state, pen->page->eyes.set, variant) || !data_words(pen, &words)) return;
    core_buf_put_char(&words, mockuppage_letter(variant < partner ? variant : partner));
    core_buf_put_str(&words, mockuppage_str(" and "));
    core_buf_put_char(&words, mockuppage_letter(variant < partner ? partner : variant));
    if (state->second != 0 && mockuppage_shows(state, variant) && mockuppage_shows(state, partner)) core_buf_put_str(&words, mockuppage_str(data_shown));
    data_view(pen, &words, "pair ", variant);
}

static void data_single(mockuppage_pen *pen, uint32_t variant) {
    const mockuppage_state *state = pen->page->state;
    core_buf_t words;
    if (!data_words(pen, &words)) return;
    core_buf_put_str(&words, mockuppage_str("Only "));
    core_buf_put_char(&words, mockuppage_letter(variant));
    if (state->second == 0 && state->variant == variant) core_buf_put_str(&words, mockuppage_str(data_shown));
    data_view(pen, &words, "only ", variant);
}

static void data_proposals(mockuppage_pen *pen) {
    const mockup_set *set = pen->page->eyes.set;
    uint32_t count = pen->page->state->agreed == 0 && set->variant_count > 1 ? set->variant_count : 0;
    core_buf_t words;
    json_w_begin_array(mockuppage_open_json(pen));
    for (uint32_t variant = 1; variant <= count; variant++) data_pair(pen, variant);
    for (uint32_t variant = 1; variant <= count; variant++) data_single(pen, variant);
    if (pen->page->state->screen != set->start && data_words(pen, &words)) {
        core_buf_put_str(&words, mockuppage_str("From the start"));
        data_view(pen, &words, "start", UINT32_MAX);
    }
    json_w_end_array(&pen->writer);
    mockuppage_set_data(pen, mockuppage_str("/look/proposals"));
}

static void data_sizes(mockuppage_pen *pen) {
    const mockuppage_state *state = pen->page->state;
    json_w_begin_array(mockuppage_open_json(pen));
    for (size_t index = 0; index < MOCKUPPAGE_WIDTHS && state->second == 0; index++) {
        const mockuppage_width *width = mockuppage_width_at(index);
        core_buf_t words;
        if (!data_words(pen, &words)) return;
        core_buf_put_str(&words, mockuppage_str(width->words));
        if (state->width == width->pixels) core_buf_put_str(&words, mockuppage_str(data_shown));
        data_view(pen, &words, "width ", width->pixels);
    }
    json_w_end_array(&pen->writer);
    mockuppage_set_data(pen, mockuppage_str("/look/sizes"));
}

static void data_note(mockuppage_pen *pen, bool wanted, const char *words) {
    if (!wanted) return;
    json_w_begin_object(&pen->writer);
    data_text(pen, "words", mockuppage_str(words));
    json_w_end_object(&pen->writer);
}

static bool data_is_too_large(const mockuppage_page *page) {
    const mockup_set *set = page->eyes.set;
    const mockuppage_state *state = page->state;
    if (state->agreed != 0 || state->phone || state->second != 0 || set->variant_count < COMPARED_VARIANTS_LEAST) return false;
    return !mockuppage_fits(set, state->variant, mockuppage_partner(set, state->variant));
}

static void data_notes(mockuppage_pen *pen) {
    const mockuppage_state *state = pen->page->state;
    json_w_begin_array(mockuppage_open_json(pen));
    data_note(pen, data_is_too_large(pen->page), "This proposal and the next one are too large to stand beside each other, so one is shown.");
    data_note(pen, state->marking, "Press the part that is wrong. The proposal itself does nothing now.");
    data_note(pen, state->note == MOCKUPPAGE_NO_JUMP, "This part leads nowhere yet.");
    data_note(pen, state->note == MOCKUPPAGE_NO_ROOM, "There are 40 remarks, and that is the most.");
    data_note(pen, state->note == MOCKUPPAGE_NO_WORDS, "Write what is wrong, in at most 2,000 bytes.");
    json_w_end_array(&pen->writer);
    mockuppage_set_data(pen, mockuppage_str("/look/notes"));
}

static const char *data_tone(const mockuppage_pen *pen, const mockuppage_remark *remark) {
    if (remark->spot.width != mockuppage_seen_width(pen->page->state)) return "quiet";
    if (remark->fate == MOCKUPPAGE_CHANGED) return "success";
    return remark->fate == MOCKUPPAGE_OPEN ? "warning" : "accent";
}

static void data_dot(mockuppage_pen *pen, const mockuppage_remark *remark) {
    json_w_begin_object(&pen->writer);
    json_w_key(&pen->writer, mockuppage_str("x"));
    json_w_u64(&pen->writer, remark->spot.place.across);
    json_w_key(&pen->writer, mockuppage_str("y"));
    json_w_u64(&pen->writer, remark->spot.place.down);
    json_w_key(&pen->writer, mockuppage_str("number"));
    json_w_u64(&pen->writer, remark->number);
    data_text(pen, "tone", mockuppage_str(data_tone(pen, remark)));
    json_w_end_object(&pen->writer);
}

static void data_place(mockuppage_pen *pen, uint32_t variant) {
    static const char *const places[MOCKUP_VARIANTS_MAX] = {"/look/place1", "/look/place2", "/look/place3"};
    const mockuppage_state *state = pen->page->state;
    core_buf_t words;
    if (!data_words(pen, &words)) return;
    if (state->writing && state->field.variant == variant) {
        core_buf_put_u64(&words, state->field.place.across);
        core_buf_put_char(&words, ' ');
        core_buf_put_u64(&words, state->field.place.down);
    }
    data_plain(pen, places[variant - 1], core_buf_str(&words), MOCKUPPAGE_LINE_BYTES);
}

static void data_marks(mockuppage_pen *pen, uint32_t variant) {
    static const char *const paths[MOCKUP_VARIANTS_MAX] = {"/look/marks1", "/look/marks2", "/look/marks3"};
    const mockuppage_state *state = pen->page->state;
    json_w_begin_array(mockuppage_open_json(pen));
    for (uint32_t index = 0; index < state->count; index++) {
        const mockuppage_remark *remark = &state->rows[index];
        if (remark->spot.variant == variant && remark->spot.screen == state->screen) data_dot(pen, remark);
    }
    json_w_end_array(&pen->writer);
    mockuppage_set_data(pen, mockuppage_str(paths[variant - 1]));
    data_place(pen, variant);
}

static void data_acts(mockuppage_pen *pen, const mockuppage_remark *remark) {
    json_w_key(&pen->writer, mockuppage_str("acts"));
    json_w_begin_array(&pen->writer);
    if (remark->fate == MOCKUPPAGE_NEW) {
        json_w_begin_object(&pen->writer);
        json_w_key(&pen->writer, mockuppage_str("number"));
        json_w_u64(&pen->writer, remark->number);
        json_w_end_object(&pen->writer);
    }
    json_w_end_array(&pen->writer);
}

static void data_remark(mockuppage_pen *pen, const mockuppage_remark *remark) {
    static const char *const fates[] = {"", " (still open)", " (changed)"};
    core_buf_t words;
    if (!data_words(pen, &words)) return;
    core_buf_put_u64(&words, remark->number);
    core_buf_put_str(&words, mockuppage_str(". "));
    mockuppage_put_spot(pen, &remark->spot, &words);
    core_buf_put_str(&words, mockuppage_str(": "));
    mockuppage_clean(&words, mockuppage_str(remark->text), MOCKUPPAGE_SHOWN_MAX);
    core_buf_put_str(&words, mockuppage_str(fates[remark->fate]));
    json_w_begin_object(&pen->writer);
    data_text(pen, "words", core_buf_str(&words));
    data_acts(pen, remark);
    json_w_end_object(&pen->writer);
}

static void data_field(mockuppage_pen *pen) {
    const mockuppage_state *state = pen->page->state;
    core_buf_t words;
    if (!data_words(pen, &words)) return;
    if (state->writing) mockuppage_put_spot(pen, &state->field, &words);
    data_plain(pen, "/look/where", core_buf_str(&words), MOCKUPPAGE_LINE_BYTES);
    json_w_begin_array(mockuppage_open_json(pen));
    if (state->writing) {
        json_w_begin_object(&pen->writer);
        data_text(pen, "text", mockuppage_str(""));
        json_w_key(&pen->writer, mockuppage_str("number"));
        json_w_u64(&pen->writer, state->next);
        json_w_end_object(&pen->writer);
    }
    json_w_end_array(&pen->writer);
    mockuppage_set_data(pen, mockuppage_str("/look/field"));
}

static void data_asking(mockuppage_pen *pen) {
    const mockuppage_state *state = pen->page->state;
    data_plain(pen, "/look/mark", mockuppage_str(state->marking ? "Stop marking" : "Mark a place"), MOCKUPPAGE_LINE_BYTES);
    json_w_bool(mockuppage_open_json(pen), state->marking);
    mockuppage_set_data(pen, mockuppage_str("/look/on"));
    data_plain(pen, "/look/screen", mockuppage_str(pen->page->eyes.set->screens[state->screen]), MOCKUPPAGE_LINE_BYTES);
    for (uint32_t variant = 1; variant <= MOCKUP_VARIANTS_MAX; variant++) {
        if (mockuppage_shows(state, variant)) data_marks(pen, variant);
    }
    data_field(pen);
    json_w_begin_array(mockuppage_open_json(pen));
    for (uint32_t index = 0; index < state->count; index++) data_remark(pen, &state->rows[index]);
    json_w_end_array(&pen->writer);
    mockuppage_set_data(pen, mockuppage_str("/look/remarks"));
}

void mockuppage_draw_data(mockuppage_pen *pen) {
    static const char *const whys[MOCKUP_VARIANTS_MAX] = {"/look/why1", "/look/why2", "/look/why3"};
    const mockuppage_page *page = pen->page;
    data_plain(pen, "/look/asked", page->asked, MOCKUPPAGE_ASKED_MAX);
    data_proposals(pen);
    data_sizes(pen);
    data_notes(pen);
    for (uint32_t variant = 1; variant <= MOCKUP_VARIANTS_MAX; variant++) {
        if (mockuppage_shows(page->state, variant)) data_plain(pen, whys[variant - 1], mockuppage_str(page->eyes.set->why[variant - 1]), MOCKUP_WHY_MAX);
    }
    json_w_u64(mockuppage_open_json(pen), page->state->width);
    mockuppage_set_data(pen, mockuppage_str("/look/width"));
    if (page->state->agreed == 0) data_asking(pen);
}
