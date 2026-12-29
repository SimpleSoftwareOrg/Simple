#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/editorial/yes_rows/yes_rows.h"

typedef struct sheet_state_keys {
    uint8_t state;
    uint8_t words;
} sheet_state_keys;

static void put_words(rows *builder, uint8_t key, core_str_t text) {
    if (text.ptr != NULL && text.len > 0u) rows_text_masked(builder, key, text, ROWS_MASK_SPACE);
}

static void put_lines(rows *builder, uint8_t key, core_str_t text) {
    if (text.ptr != NULL && text.len > 0u) rows_text(builder, key, text);
}

static void put_moment(rows *builder, uint8_t key, int64_t moment) {
    if (moment > 0) rows_signed(builder, key, moment);
}

static void put_number(rows *builder, uint8_t key, const uint8_t item_id[POSTING_COLUMNS_ID_BYTES]) {
    char digits[POSTING_COLUMNS_ID_HEX_BYTES];
    posting_view_buf buf = {.data = digits, .cap = sizeof digits};
    posting_view_buf_hex(&buf, item_id, POSTING_COLUMNS_ID_BYTES);
    if (buf.used == sizeof digits) rows_text(builder, key, (core_str_t){digits, sizeof digits});
}

static void put_open(rows *builder, uint8_t key, const posting_columns_item *item) {
    char link[sizeof "post:" - 1u + POSTING_COLUMNS_ID_HEX_BYTES];
    posting_view_buf buf = {.data = link, .cap = sizeof link};
    if (item->has_post_id == 0u) return;
    posting_view_buf_cstr(&buf, "post:");
    posting_view_buf_hex(&buf, item->post_id, POSTING_COLUMNS_ID_BYTES);
    if (buf.used == sizeof link) rows_text(builder, key, (core_str_t){link, sizeof link});
}

static void put_state(rows *builder, sheet_state_keys keys, uint8_t state) {
    const char *word = posting_columns_state_word(state);
    if (word == NULL) return;
    rows_text(builder, keys.state, core_str_from_cstr(word));
    rows_text(builder, keys.words, core_str_from_cstr(posting_columns_state_short(state)));
}

void posting_sheets_put_waiting(rows *builder, const posting_columns_waiting *waiting) {
    static const sheet_state_keys keys = {POSTING_SHEETS_WAITING_KEY_STATE, POSTING_SHEETS_WAITING_KEY_STATE_WORDS};
    const posting_columns_item *item = &waiting->item;
    if (item->has_item_id == 0u) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_WAITING);
    put_number(builder, POSTING_SHEETS_WAITING_KEY_ID, item->item_id);
    put_open(builder, POSTING_SHEETS_WAITING_KEY_OPEN, item);
    put_words(builder, POSTING_SHEETS_WAITING_KEY_TITLE, item->title);
    if (item->has_night != 0u) rows_signed(builder, POSTING_SHEETS_WAITING_KEY_NIGHT, item->night);
    put_words(builder, POSTING_SHEETS_WAITING_KEY_CHANNEL, item->channel);
    put_state(builder, keys, item->state);
    put_moment(builder, POSTING_SHEETS_WAITING_KEY_LEAVES, item->leaves);
    posting_sheets_put_sentence(builder, POSTING_SHEETS_WAITING_KEY_NEEDS, posting_sheets_told(item->needs, item->state));
    put_words(builder, POSTING_SHEETS_WAITING_KEY_BEGINNING, waiting->beginning);
    rows_unsigned(builder, POSTING_SHEETS_WAITING_KEY_TEST, item->test != 0u ? 1u : 0u);
}

void posting_sheets_put_planned(rows *builder, const posting_columns_waiting *planned) {
    const posting_columns_item *item = &planned->item;
    if (item->has_item_id == 0u) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_PLANNED);
    put_number(builder, POSTING_SHEETS_PLANNED_KEY_ID, item->item_id);
    put_open(builder, POSTING_SHEETS_PLANNED_KEY_OPEN, item);
    put_words(builder, POSTING_SHEETS_PLANNED_KEY_TITLE, item->title);
    if (item->has_night != 0u) rows_signed(builder, POSTING_SHEETS_PLANNED_KEY_NIGHT, item->night);
    put_words(builder, POSTING_SHEETS_PLANNED_KEY_CHANNEL, item->channel);
    put_moment(builder, POSTING_SHEETS_PLANNED_KEY_LEAVES, item->leaves);
    put_words(builder, POSTING_SHEETS_PLANNED_KEY_BEGINNING, planned->beginning);
    rows_unsigned(builder, POSTING_SHEETS_PLANNED_KEY_TEST, item->test != 0u ? 1u : 0u);
}

void posting_sheets_put_not_sent(rows *builder, const posting_columns_waiting *not_sent) {
    static const sheet_state_keys keys = {POSTING_SHEETS_NOT_SENT_KEY_STATE, POSTING_SHEETS_NOT_SENT_KEY_STATE_WORDS};
    const posting_columns_item *item = &not_sent->item;
    if (item->has_item_id == 0u) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_NOT_SENT);
    put_number(builder, POSTING_SHEETS_NOT_SENT_KEY_ID, item->item_id);
    put_open(builder, POSTING_SHEETS_NOT_SENT_KEY_OPEN, item);
    put_words(builder, POSTING_SHEETS_NOT_SENT_KEY_TITLE, item->title);
    if (item->has_night != 0u) rows_signed(builder, POSTING_SHEETS_NOT_SENT_KEY_NIGHT, item->night);
    put_words(builder, POSTING_SHEETS_NOT_SENT_KEY_CHANNEL, item->channel);
    put_state(builder, keys, POSTING_COLUMNS_STATE_NOT_SENT);
    put_moment(builder, POSTING_SHEETS_NOT_SENT_KEY_LEAVES, item->leaves);
    posting_sheets_put_sentence(builder, POSTING_SHEETS_NOT_SENT_KEY_NEEDS, posting_sheets_told(item->needs, POSTING_COLUMNS_STATE_NOT_SENT));
    posting_sheets_put_sentence(builder, POSTING_SHEETS_NOT_SENT_KEY_STEP, posting_sheets_told(item->step, POSTING_COLUMNS_STATE_NONE));
    put_words(builder, POSTING_SHEETS_NOT_SENT_KEY_BEGINNING, not_sent->beginning);
    rows_unsigned(builder, POSTING_SHEETS_NOT_SENT_KEY_TEST, item->test != 0u ? 1u : 0u);
}

static void put_row(rows *builder, uint16_t shape, const posting_columns_waiting *row) {
    if (shape == POSTING_SHEETS_SHAPE_PLANNED) posting_sheets_put_planned(builder, row);
    else if (shape == POSTING_SHEETS_SHAPE_NOT_SENT) posting_sheets_put_not_sent(builder, row);
    else posting_sheets_put_waiting(builder, row);
}

static void gather_list_row(const posting_page_wait_source *source, uint32_t index, posting_sheets_source *said, posting_columns_waiting *row) {
    if (source->chosen[index].kind == POSTING_PAGE_ROW_LEFT) {
        posting_sheets_gather_left(source, source->chosen[index].slot, said, row);
        return;
    }
    posting_sheets_gather(source, index, said, row);
}

static uint8_t channel_of_row(const posting_page_wait_source *source, uint32_t index, const posting_sheets_viewer *viewer) {
    const posting_order_key *item = &source->chosen[index];
    if (item->kind != POSTING_PAGE_ROW_LEFT) return source->channel_of == NULL ? 0u : source->channel_of(source->ctx, item);
    if (viewer == NULL || viewer->goes.content == NULL || item->slot >= POSTING_CONTENT_POSTS_CAP) return 0u;
    return viewer->goes.content->posts[item->slot].channel;
}

static bool posting_sheets_list_many_channels(const posting_page_wait_source *source, const posting_sheets_viewer *viewer) {
    uint8_t first = 0u;
    for (uint32_t index = 0u; index < source->chosen_count; index++) {
        const uint8_t channel = channel_of_row(source, index, viewer);
        if (first != 0u && channel != 0u && channel != first) return true;
        if (first == 0u) first = channel;
    }
    return false;
}

static void put_list(rows *builder, const posting_page_wait_source *source, uint16_t shape, const posting_sheets_viewer *viewer) {
    const uint64_t shown = (uint64_t)source->offset + source->chosen_count;
    const bool many_channels = posting_sheets_list_many_channels(source, viewer);
    const uint64_t rest = source->total > shown ? source->total - shown : 0u;
    for (uint32_t index = 0u; index < source->chosen_count; index++) {
        posting_sheets_source said = {.viewer = viewer};
        posting_columns_waiting row;
        gather_list_row(source, index, &said, &row);
        if (shape == POSTING_SHEETS_SHAPE_NOT_SENT) row.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
        put_row(builder, shape, &row);
        posting_sheets_say_row(builder, shape, &row, &said);
        posting_sheets_put_channel_line(builder, row.item.channel, many_channels);
    }
    if (rest > 0u) rows_rest(builder, shape, rest);
}

static bool wants_looks(const posting_sheets_source *source, const posting_columns_item *item, posting_sheets_kind kind) {
    const shown_state_facts facts = posting_sheets_facts_of(source);
    if (kind != POSTING_SHEETS_PLANNED || item->state == POSTING_COLUMNS_STATE_NOT_SURE) return true;
    return shown_state_unwanted_online(item, &facts);
}

void posting_sheets_fill_list(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer, posting_sheets_kind kind) {
    const uint64_t shown = (uint64_t)source->offset + source->chosen_count;
    const bool many_channels = posting_sheets_list_many_channels(source, viewer);
    for (uint32_t index = 0u; index < source->chosen_count; index++) {
        posting_sheets_source said = {.viewer = viewer};
        posting_columns_waiting row;
        gather_list_row(source, index, &said, &row);
        if (kind == POSTING_SHEETS_NOT_SENT) row.item.state = POSTING_COLUMNS_STATE_NOT_SENT;
        posting_sheets_put_row(builder, &(const posting_sheets_line){.row = &row, .source = &said, .many_channels = many_channels,
                                                                     .wants_looks = wants_looks(&said, &row.item, kind)});
    }
    if (source->total > shown) rows_rest(builder, POSTING_SHEETS_SHAPE_POST, source->total - shown);
}

void posting_sheets_fill_waiting(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer) {
    put_list(builder, source, POSTING_SHEETS_SHAPE_WAITING, viewer);
}

void posting_sheets_fill_planned(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer) {
    put_list(builder, source, POSTING_SHEETS_SHAPE_PLANNED, viewer);
}

void posting_sheets_fill_not_sent(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer) {
    put_list(builder, source, POSTING_SHEETS_SHAPE_NOT_SENT, viewer);
}

static uint32_t unread_of(const posting_columns_show *post) {
    return post->text.len > POSTING_COLUMNS_TEXT_MAX_BYTES ? post->unread | POSTING_COLUMNS_UNREAD_TEXT : post->unread;
}

static void put_post_head(rows *builder, const posting_columns_show *post) {
    static const sheet_state_keys keys = {POSTING_SHEETS_POST_KEY_STATE, POSTING_SHEETS_POST_KEY_STATE_WORDS};
    const posting_columns_item *item = &post->item;
    put_number(builder, POSTING_SHEETS_POST_KEY_ID, item->item_id);
    if ((post->unread & POSTING_COLUMNS_UNREAD_TITLE) == 0u) put_words(builder, POSTING_SHEETS_POST_KEY_TITLE, item->title);
    put_words(builder, POSTING_SHEETS_POST_KEY_CHANNEL, item->channel);
    put_state(builder, keys, item->state);
    posting_sheets_put_sentence(builder, POSTING_SHEETS_POST_KEY_STATE_SAYS, posting_sheets_says(post->state_says, post->item.state));
    if ((post->unread & POSTING_COLUMNS_UNREAD_LEAVES) == 0u) {
        put_moment(builder, POSTING_SHEETS_POST_KEY_LEAVES, item->leaves);
        put_words(builder, POSTING_SHEETS_POST_KEY_LEAVES_WORDS, item->leaves_words);
    }
    posting_sheets_put_sentence(builder, POSTING_SHEETS_POST_KEY_NEEDS, posting_sheets_told(item->needs, item->state));
    posting_sheets_put_sentence(builder, POSTING_SHEETS_POST_KEY_STEP, posting_sheets_told(item->step, POSTING_COLUMNS_STATE_NONE));
}

static void put_post_night(rows *builder, const posting_columns_show *post) {
    if (post->has_day != 0u && (post->unread & POSTING_COLUMNS_UNREAD_DAY) == 0u) rows_signed(builder, POSTING_SHEETS_POST_KEY_DAY, post->day);
    if ((post->unread & POSTING_COLUMNS_UNREAD_STARTS) != 0u) return;
    put_moment(builder, POSTING_SHEETS_POST_KEY_STARTS, post->starts);
    put_moment(builder, POSTING_SHEETS_POST_KEY_ENDS, post->ends);
}

static void put_prices(rows *builder, core_str_t prices) {
    if (prices.len > 0u && memchr(prices.ptr, '\n', prices.len) != NULL) rows_text(builder, POSTING_SHEETS_POST_KEY_PRICES, prices);
    else put_words(builder, POSTING_SHEETS_POST_KEY_PRICES, prices);
}

static void put_post_body(rows *builder, const posting_columns_show *post) {
    if ((unread_of(post) & POSTING_COLUMNS_UNREAD_TEXT) == 0u) put_lines(builder, POSTING_SHEETS_POST_KEY_TEXT, post->text);
    put_post_night(builder, post);
    put_prices(builder, post->prices);
    if ((post->unread & POSTING_COLUMNS_UNREAD_BUTTON) == 0u) put_words(builder, POSTING_SHEETS_POST_KEY_BUTTON, post->button);
    rows_unsigned(builder, POSTING_SHEETS_POST_KEY_TEST, post->item.test != 0u ? 1u : 0u);
}

void posting_sheets_put_post(rows *builder, const posting_columns_show *post) {
    if (post->item.has_item_id == 0u) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_POST);
    put_post_head(builder, post);
    put_post_body(builder, post);
}

static void put_picture(rows *builder, const posting_columns_picture *picture) {
    if (picture->has_item_id == 0u) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_PICTURE);
    put_number(builder, POSTING_SHEETS_PICTURE_KEY_ID, picture->item_id);
    put_words(builder, POSTING_SHEETS_PICTURE_KEY_NAME, picture->name);
}

static void put_place(rows *builder, const posting_columns_place *place) {
    static const sheet_state_keys keys = {POSTING_SHEETS_PLACE_KEY_STATE, POSTING_SHEETS_PLACE_KEY_STATE_WORDS};
    if (place->has_item_id == 0u) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_PLACE);
    put_number(builder, POSTING_SHEETS_PLACE_KEY_ID, place->item_id);
    put_words(builder, POSTING_SHEETS_PLACE_KEY_CHANNEL, place->channel);
    put_state(builder, keys, place->state);
    put_moment(builder, POSTING_SHEETS_PLACE_KEY_SINCE, place->since);
    posting_sheets_put_sentence(builder, POSTING_SHEETS_PLACE_KEY_SAYS, posting_sheets_says(place->says, place->state));
}

static bool is_note(const posting_columns_note *note, const char *name) {
    return core_str_eq(note->note_id, core_str_from_cstr(name));
}

static core_str_t words_of_note(const posting_columns_note *note) {
    return posting_sheets_told(note->text, is_note(note, "not_sent") ? POSTING_COLUMNS_STATE_NOT_SENT : POSTING_COLUMNS_STATE_NONE);
}

void posting_sheets_put_note(rows *builder, const posting_columns_note *note) {
    if (note->note_id.len == 0u || is_note(note, "content_hash")) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_NOTE);
    rows_text(builder, POSTING_SHEETS_NOTE_KEY_ID, note->note_id);
    posting_sheets_put_sentence(builder, POSTING_SHEETS_NOTE_KEY_TEXT, words_of_note(note));
}

static core_str_t reason_of(const posting_columns_note *note) {
    static const char label[] = "not sent: ";
    const size_t bytes = sizeof label - 1u;
    const core_str_t text = note->text;
    const bool has_label = text.len >= bytes && memcmp(text.ptr, label, bytes) == 0;
    return has_label ? (core_str_t){text.ptr + bytes, text.len - bytes} : text;
}

bool posting_sheets_is_said_above(const posting_columns_note *note, const posting_columns_show *post, bool has_date) {
    const uint8_t state = POSTING_COLUMNS_STATE_NOT_SENT;
    if (is_note(note, "no_event") || posting_sheets_comes_first(note)) return true;
    if (is_note(note, "date")) return has_date;
    if (is_note(note, "wait")) return post->item.state == POSTING_COLUMNS_STATE_SENDING;
    if (!is_note(note, "not_sent")) return false;
    return core_str_eq(posting_sheets_told(note->text, state), posting_sheets_says(post->state_says, state)) ||
           core_str_eq(posting_sheets_told(reason_of(note), state), posting_sheets_told(post->item.needs, state));
}

static void put_places(rows *builder, const posting_page_show_source *source, uint32_t places) {
    for (uint32_t index = 0u; index < places; index++) put_place(builder, &source->room->work->places[index]);
    if (source->room->place_total > places) rows_rest(builder, POSTING_SHEETS_SHAPE_PLACE, source->room->place_total - places);
}

__attribute__((noinline)) static void put_step_of_post(rows *builder, const posting_columns_item *item, const posting_sheets_source *said) {
    posting_columns_item asked = *item;
    if (said->is_reason_added != 0u) asked.needs = (core_str_t){0};
    posting_sheets_put_step(builder, &asked, said);
}

static void put_post_words(rows *builder, const posting_page_show_work *work, const posting_sheets_source *said, const posting_page_fill_plan *plan) {
    const posting_columns_waiting row = {.item = work->show.item, .beginning = work->show.item.title};
    const core_str_t says = posting_sheets_says(work->show.state_says, work->show.item.state);
    posting_sheets_put_where(builder, &row.item, said);
    posting_sheets_say_row(builder, POSTING_SHEETS_SHAPE_POST, &row, said);
    posting_sheets_put_facts(builder, &work->show, said);
    for (uint32_t index = 0u; index < plan->places_fit; index++) posting_sheets_put_place_fact(builder, &work->places[index], says, index);
    for (uint32_t index = 0u; index < plan->notes_fit; index++) posting_sheets_put_first(builder, &work->notes[index]);
    put_step_of_post(builder, &work->show.item, said);
}

static void put_notes(rows *builder, const posting_page_show_work *work, const posting_page_fill_plan *plan, const posting_sheets_source *said) {
    const bool has_date = posting_sheets_put_date(builder, &work->show, said->start_utc);
    for (uint32_t index = 0u; index < plan->pics_fit; index++) put_picture(builder, &work->pics[index]);
    for (uint32_t index = 0u; index < plan->notes_fit; index++) {
        posting_columns_note note = work->notes[index];
        if (posting_sheets_is_said_above(&note, &work->show, has_date)) continue;
        note.text = posting_sheets_without_refused_steps(said->viewer, note.text);
        if (note.text.len > 0u || work->notes[index].text.len == 0u) posting_sheets_put_note(builder, &note);
    }
}

static void put_about_text(rows *builder, const posting_columns_show *post, const posting_content_state *content,
                           text_look_out *look_room) {
    const uint32_t unread = unread_of(post);
    posting_sheets_put_unread(builder, unread);
    posting_sheets_put_signs(builder, post->text);
    if ((unread & POSTING_COLUMNS_UNREAD_TEXT) == 0u) posting_sheets_put_look(builder, post, content, look_room);
}

static core_str_t reason_in_notes(const posting_page_show_work *work, uint32_t notes) {
    for (uint32_t index = 0u; index < notes; index++) {
        if (is_note(&work->notes[index], "not_sent")) return reason_of(&work->notes[index]);
    }
    return (core_str_t){0};
}

static void put_reason_of_post(posting_page_show_work *work, const posting_page_fill_plan *plan, posting_sheets_source *said) {
    posting_columns_item *item = &work->show.item;
    const shown_state_facts facts = posting_sheets_facts_of(said);
    const size_t before = item->needs.len;
    if (before == 0u && item->state == POSTING_COLUMNS_STATE_NOT_SENT) item->needs = reason_in_notes(work, plan->notes_fit);
    shown_state_put_reason(item, &facts);
    said->is_reason_added = item->needs.len != before ? 1u : 0u;
}

static void note_states(posting_page_show_work *work, const posting_page_fill_plan *plan, posting_sheets_source *said) {
    shown_state_facts facts;
    if (posting_sheets_note_state(&work->show.item, said)) work->show.state_says = (core_str_t){0};
    if (posting_sheets_says(work->show.state_says, work->show.item.state).len == 0u)
        work->show.state_says = core_str_from_cstr(posting_sheets_says_left(&work->show.item, said));
    put_reason_of_post(work, plan, said);
    facts = posting_sheets_facts_of(said);
    for (uint32_t index = 0u; index < plan->places_fit; index++) shown_state_note_place(&work->places[index], said->content, facts.goes);
}

static void put_yes(rows *builder, const posting_page_show_source *source, const posting_sheets_viewer *viewer) {
    yes_rows_ask ask = {0};
    if (viewer == NULL || source->input->base.has_post_id == 0u) return;
    ask = (yes_rows_ask){.posts = viewer->posts, .content = viewer->goes.content, .post_id = source->input->base.post_id,
                         .hides_person = viewer->only_looks};
    yes_rows_put(builder, &ask);
}

void posting_sheets_fill_post(rows *builder, const posting_page_show_source *source, const posting_sheets_viewer *viewer,
                              text_look_out *look_room) {
    posting_page_show_work *work = source->room->work;
    posting_sheets_source said = posting_sheets_source_of(&source->input->base, viewer);
    posting_page_fill_plan plan;
    posting_page_plan_show(source, &plan);
    if (work->show.item.has_item_id == 0u) return;
    posting_sheets_hide_post(work, &plan, viewer);
    note_states(work, &plan, &said);
    posting_sheets_put_post(builder, &work->show);
    put_post_words(builder, work, &said, &plan);
    put_places(builder, source, plan.places_fit);
    put_notes(builder, work, &plan, &said);
    put_about_text(builder, &work->show, said.content, look_room);
    put_yes(builder, source, viewer);
}
