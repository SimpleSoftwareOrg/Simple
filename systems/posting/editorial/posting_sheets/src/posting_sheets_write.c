#include <string.h>

#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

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
    put_words(builder, POSTING_SHEETS_WAITING_KEY_NEEDS, posting_sheets_told(item->needs, item->state));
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
    put_words(builder, POSTING_SHEETS_NOT_SENT_KEY_NEEDS, posting_sheets_told(item->needs, POSTING_COLUMNS_STATE_NOT_SENT));
    put_words(builder, POSTING_SHEETS_NOT_SENT_KEY_STEP, posting_sheets_told(item->step, POSTING_COLUMNS_STATE_NONE));
    rows_unsigned(builder, POSTING_SHEETS_NOT_SENT_KEY_TEST, item->test != 0u ? 1u : 0u);
}

typedef void (*sheet_put_fn)(rows *builder, const posting_columns_waiting *row);

static void put_list(rows *builder, const posting_page_wait_source *source, uint16_t shape, sheet_put_fn put_row) {
    const uint64_t shown = (uint64_t)source->offset + source->chosen_count;
    for (uint32_t index = 0u; index < source->chosen_count; index++) {
        posting_view_buf words = {.data = source->room->row_text, .cap = source->room->row_text_cap, .parts = source->room->parts};
        posting_columns_waiting row;
        posting_page_gather_and_build(source, index, &words, &row);
        put_row(builder, &row);
    }
    if (source->total > shown) rows_rest(builder, shape, source->total - shown);
}

void posting_sheets_fill_waiting(rows *builder, const posting_page_wait_source *source) {
    put_list(builder, source, POSTING_SHEETS_SHAPE_WAITING, posting_sheets_put_waiting);
}

void posting_sheets_fill_planned(rows *builder, const posting_page_wait_source *source) {
    put_list(builder, source, POSTING_SHEETS_SHAPE_PLANNED, posting_sheets_put_planned);
}

void posting_sheets_fill_not_sent(rows *builder, const posting_page_wait_source *source) {
    put_list(builder, source, POSTING_SHEETS_SHAPE_NOT_SENT, posting_sheets_put_not_sent);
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
    put_words(builder, POSTING_SHEETS_POST_KEY_STATE_SAYS, posting_sheets_told(post->state_says, post->item.state));
    if ((post->unread & POSTING_COLUMNS_UNREAD_LEAVES) == 0u) {
        put_moment(builder, POSTING_SHEETS_POST_KEY_LEAVES, item->leaves);
        put_words(builder, POSTING_SHEETS_POST_KEY_LEAVES_WORDS, item->leaves_words);
    }
    put_words(builder, POSTING_SHEETS_POST_KEY_NEEDS, posting_sheets_told(item->needs, item->state));
    put_words(builder, POSTING_SHEETS_POST_KEY_STEP, posting_sheets_told(item->step, POSTING_COLUMNS_STATE_NONE));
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
    put_words(builder, POSTING_SHEETS_PLACE_KEY_SAYS, posting_sheets_told(place->says, place->state));
}

void posting_sheets_put_note(rows *builder, const posting_columns_note *note) {
    if (note->note_id.len == 0u) return;
    rows_begin(builder, POSTING_SHEETS_SHAPE_NOTE);
    rows_text(builder, POSTING_SHEETS_NOTE_KEY_ID, note->note_id);
    put_lines(builder, POSTING_SHEETS_NOTE_KEY_TEXT, posting_sheets_told(note->text, POSTING_COLUMNS_STATE_NONE));
}

void posting_sheets_fill_post(rows *builder, const posting_page_show_source *source) {
    const posting_page_show_work *work = source->room->work;
    posting_page_fill_plan plan;
    posting_page_plan_show(source, &plan);
    if (work->show.item.has_item_id == 0u) return;
    posting_sheets_put_post(builder, &work->show);
    for (uint32_t index = 0u; index < plan.pics_fit; index++) put_picture(builder, &work->pics[index]);
    for (uint32_t index = 0u; index < plan.places_fit; index++) put_place(builder, &work->places[index]);
    if (source->room->place_total > plan.places_fit) rows_rest(builder, POSTING_SHEETS_SHAPE_PLACE, source->room->place_total - plan.places_fit);
    for (uint32_t index = 0u; index < plan.notes_fit; index++) posting_sheets_put_note(builder, &work->notes[index]);
    posting_sheets_put_unread(builder, unread_of(&work->show));
}
