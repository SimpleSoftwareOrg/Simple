#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static bool is_note(const posting_columns_note *note, const char *name) {
    return core_str_eq(note->note_id, core_str_from_cstr(name));
}

static core_str_t reason_of(const posting_columns_note *note) {
    static const char label[] = "not sent: ";
    const size_t bytes = sizeof label - 1u;
    const core_str_t text = note->text;
    return core_str_starts_with(text, core_str_from_cstr(label)) ? (core_str_t){text.ptr + bytes, text.len - bytes} : text;
}

static core_str_t reason_in_notes(const posting_sheets_whole *whole) {
    for (uint32_t index = 0u; index < whole->plan.notes_fit; index++) {
        if (is_note(&whole->work->notes[index], "not_sent")) return reason_of(&whole->work->notes[index]);
    }
    return (core_str_t){0};
}

static void find_reason(posting_sheets_whole *whole) {
    posting_columns_item *item = &whole->work->show.item;
    const shown_state_facts facts = posting_sheets_facts_of(&whole->source);
    const size_t before = item->needs.len;
    if (before == 0u && item->state == POSTING_COLUMNS_STATE_NOT_SENT) item->needs = reason_in_notes(whole);
    shown_state_put_reason(item, &facts);
    whole->source.is_reason_added = item->needs.len != before ? 1u : 0u;
}

static void find_states(posting_sheets_whole *whole) {
    const shown_state_facts facts = posting_sheets_facts_of(&whole->source);
    posting_page_show_work *work = whole->work;
    const uint8_t before = work->show.item.state;
    posting_sheets_note_state(&work->show.item, &whole->source);
    if (work->show.item.state != before) work->show.state_says = (core_str_t){0};
    find_reason(whole);
    for (uint32_t index = 0u; index < whole->plan.places_fit; index++) shown_state_note_place(&work->places[index], whole->source.content, facts.goes);
}

static void put_first_facts(rows *builder, const posting_sheets_whole *whole) {
    const posting_columns_show *post = &whole->work->show;
    posting_columns_waiting row = {.item = post->item};
    const posting_sheets_line line = {.row = &row, .source = &whole->source};
    row.item.has_night = post->has_day != 0u && (whole->unread & POSTING_COLUMNS_UNREAD_DAY) == 0u ? 1u : 0u;
    row.item.night = post->day;
    if ((whole->unread & POSTING_COLUMNS_UNREAD_LEAVES) != 0u) row.item.leaves = 0;
    if ((whole->unread & POSTING_COLUMNS_UNREAD_TITLE) != 0u) row.item.title = (core_str_t){0};
    posting_sheets_put_row(builder, &line);
}

static void put_state_words(rows *builder, const posting_sheets_whole *whole) {
    static const posting_sheets_said_keys keys = {POSTING_ROW_KEY_SAYS, POSTING_ROW_KEY_SAYS_UNSAID};
    const posting_columns_show *post = &whole->work->show;
    const core_str_t says = posting_sheets_more_than_a_word(post->state_says);
    const char *left = says.len > 0u ? NULL : posting_sheets_left_there(&post->item, &whole->source);
    posting_sheets_put_said(builder, keys, says, post->item.state);
    if (left != NULL) rows_text(builder, POSTING_ROW_KEY_LEFT_THERE, core_str_from_cstr(left));
}

static void put_step(rows *builder, const posting_sheets_whole *whole) {
    posting_columns_item asked = whole->work->show.item;
    if (whole->source.is_reason_added != 0u) asked.needs = (core_str_t){0};
    posting_sheets_put_next_step(builder, &asked, &whole->source);
    posting_sheets_put_call(builder, &asked, &whole->source);
}

static bool put_moments(rows *builder, const posting_sheets_whole *whole) {
    static const posting_sheets_moment_keys starts = {POSTING_ROW_KEY_STARTS_AT, POSTING_ROW_KEY_STARTS_OTHER_YEAR};
    static const posting_sheets_moment_keys ends = {POSTING_ROW_KEY_ENDS_AT, POSTING_ROW_KEY_ENDS_OTHER_YEAR};
    static const posting_sheets_moment_keys event = {POSTING_ROW_KEY_EVENT_AT, POSTING_ROW_KEY_STARTS_OTHER_YEAR};
    const posting_columns_show *post = &whole->work->show;
    if ((whole->unread & POSTING_COLUMNS_UNREAD_STARTS) != 0u) return false;
    posting_sheets_put_moment(builder, starts, post->starts, whole->source.viewer);
    posting_sheets_put_moment(builder, ends, post->ends, whole->source.viewer);
    if (post->starts > 0 || whole->source.start_utc <= 0) return false;
    posting_sheets_put_moment(builder, event, whole->source.start_utc, whole->source.viewer);
    return true;
}

static void put_body(rows *builder, const posting_sheets_whole *whole) {
    const posting_columns_show *post = &whole->work->show;
    const bool has_button = post->button.len > 0u && !core_str_eq(post->button, core_str_from_cstr("none"));
    if (has_button && (whole->unread & POSTING_COLUMNS_UNREAD_BUTTON) == 0u) posting_sheets_put_words(builder, POSTING_ROW_KEY_BUTTON, post->button);
    if (post->text.len > 0u && (whole->unread & POSTING_COLUMNS_UNREAD_TEXT) == 0u) rows_text(builder, POSTING_ROW_KEY_TEXT, post->text);
}

static void put_pictures(rows *builder, const posting_sheets_whole *whole) {
    for (uint32_t index = 0u; index < whole->plan.pics_fit; index++) {
        const posting_columns_picture *picture = &whole->work->pics[index];
        if (picture->has_item_id == 0u) continue;
        rows_begin(builder, POSTING_SHEETS_SHAPE_PICTURE);
        posting_sheets_put_number(builder, POSTING_PICTURE_KEY_ID, picture->item_id);
        posting_sheets_put_words(builder, POSTING_PICTURE_KEY_NAME, picture->name);
    }
}

static void put_place(rows *builder, const posting_columns_place *place, const posting_sheets_whole *whole) {
    static const posting_sheets_moment_keys since = {POSTING_PLACE_KEY_SINCE_AT, POSTING_PLACE_KEY_OTHER_YEAR};
    const posting_columns_show *post = &whole->work->show;
    static const posting_sheets_said_keys keys = {POSTING_PLACE_KEY_SAYS, POSTING_PLACE_KEY_UNSAID};
    const char *state = posting_columns_state_word(place->state);
    const core_str_t says = posting_sheets_more_than_a_word(place->says);
    if (place->has_item_id == 0u) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_PLACE);
    posting_sheets_put_number(builder, POSTING_PLACE_KEY_ID, place->item_id);
    posting_sheets_put_words(builder, POSTING_PLACE_KEY_CHANNEL, place->channel);
    if (state != NULL) rows_text(builder, POSTING_PLACE_KEY_STATE, core_str_from_cstr(state));
    posting_sheets_put_moment(builder, since, place->since, whole->source.viewer);
    if (posting_sheets_same_said(says, posting_sheets_more_than_a_word(post->state_says), place->state)) return;
    posting_sheets_put_said(builder, keys, says, place->state);
}

static void put_places(rows *builder, const posting_sheets_whole *whole) {
    const uint32_t places = whole->plan.places_fit;
    const uint32_t total = whole->page->room->place_total;
    for (uint32_t index = 0u; index < places; index++) put_place(builder, &whole->work->places[index], whole);
    if (total > places) rows_rest(builder, POSTING_SHEETS_SHAPE_PLACE, total - places);
}

static bool comes_first(const posting_columns_note *note) {
    return core_str_starts_with(note->note_id, core_str_from_cstr("look_first")) ||
           core_str_starts_with(note->note_id, core_str_from_cstr("settle_first"));
}

static bool is_said_above(const posting_columns_note *note, const posting_columns_show *post, bool has_event_at) {
    const uint8_t state = POSTING_COLUMNS_STATE_NOT_SENT;
    if (is_note(note, "no_event") || is_note(note, "content_hash") || comes_first(note)) return true;
    if (is_note(note, "date")) return has_event_at;
    if (is_note(note, "wait")) return post->item.state == POSTING_COLUMNS_STATE_SENDING;
    if (!is_note(note, "not_sent")) return false;
    return posting_sheets_same_said(note->text, posting_sheets_more_than_a_word(post->state_says), state) ||
           posting_sheets_same_said(reason_of(note), post->item.needs, state);
}

static void put_firsts(rows *builder, const posting_sheets_whole *whole) {
    for (uint32_t index = 0u; index < whole->plan.notes_fit; index++) {
        const posting_columns_note *note = &whole->work->notes[index];
        const bool is_rejected = core_str_find(note->text, core_str_from_cstr("rejected")) != CORE_NPOS;
        const bool is_to_settle = core_str_starts_with(note->note_id, core_str_from_cstr("settle_first"));
        const char *look = is_rejected ? "rejected" : "lost";
        if (!comes_first(note)) continue;
        posting_sheets_put_what(builder, POSTING_SHEETS_SHAPE_FIRST, note->note_id, is_to_settle ? "settle" : look);
    }
}

static void put_notes(rows *builder, const posting_sheets_whole *whole, bool has_event_at) {
    static const posting_sheets_said_keys keys = {POSTING_NOTE_KEY_TEXT, POSTING_NOTE_KEY_UNSAID};
    for (uint32_t index = 0u; index < whole->plan.notes_fit; index++) {
        const posting_columns_note *note = &whole->work->notes[index];
        const core_str_t text = posting_sheets_without_refused_steps(whole->source.viewer, note->text);
        if (note->note_id.len == 0u || text.len == 0u || is_said_above(note, &whole->work->show, has_event_at)) continue;
        rows_begin(builder, POSTING_SHEETS_SHAPE_NOTE);
        rows_text(builder, POSTING_NOTE_KEY_ID, note->note_id);
        posting_sheets_put_said(builder, keys, text, is_note(note, "not_sent") ? POSTING_COLUMNS_STATE_NOT_SENT : POSTING_COLUMNS_STATE_NONE);
    }
}

static void put_facts(rows *builder, const posting_sheets_whole *whole) {
    const posting_columns_show *post = &whole->work->show;
    bool has_event_at;
    put_first_facts(builder, whole);
    posting_sheets_put_service(builder, &post->item, &whole->source);
    put_state_words(builder, whole);
    posting_sheets_put_when(builder, post, &whole->source);
    put_step(builder, whole);
    has_event_at = put_moments(builder, whole);
    put_body(builder, whole);
    posting_sheets_put_looks(builder, &post->item, &whole->source);
    posting_sheets_put_prices(builder, whole->page);
    put_pictures(builder, whole);
    put_places(builder, whole);
    put_firsts(builder, whole);
    put_notes(builder, whole, has_event_at);
    if ((whole->unread & POSTING_COLUMNS_UNREAD_TEXT) == 0u) posting_sheets_put_finds(builder, post, whole->source.content, whole->look_room);
    posting_sheets_put_not_read(builder, whole->unread, post->text);
}

void posting_sheets_put_whole(rows *builder, posting_sheets_whole *whole) {
    const posting_columns_show *post = &whole->work->show;
    if (post->item.has_item_id == 0u) return;
    whole->unread = post->text.len > POSTING_COLUMNS_TEXT_MAX_BYTES ? post->unread | POSTING_COLUMNS_UNREAD_TEXT : post->unread;
    posting_sheets_hide_post(whole->work, &whole->plan, whole->source.viewer);
    find_states(whole);
    put_facts(builder, whole);
}

void posting_sheets_fill_whole(rows *builder, const posting_page_show_source *source, const posting_sheets_viewer *viewer, text_look_out *look_room) {
    posting_sheets_whole whole = {.page = source, .work = source->room->work,
                                  .source = posting_sheets_source_of(&source->input->base, viewer), .look_room = look_room};
    posting_page_plan_show(source, &whole.plan);
    posting_sheets_put_whole(builder, &whole);
}
