#include <string.h>

#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

static bool is_under_way(const posting_content_pub *pub) {
    if (pub->change == POSTING_BOOK_CHANGE_CALL_OUT) return true;
    return pub->sent.is_under_way != 0u && (pub->state == EDITORIAL_PUB_DUE_STATE || pub->state == EDITORIAL_PUB_IN_FLIGHT_STATE);
}

static bool is_lost(const posting_content_pub *pub) {
    if (pub->is_lost != 0u || pub->state == EDITORIAL_PUB_UNKNOWN_STATE) return true;
    return pub->state == EDITORIAL_PUB_WAITS_PERSON_STATE && pub->wait_reason == EDITORIAL_WAIT_UNKNOWN;
}

uint8_t posting_sheets_state_of_call(const posting_content_pub *pub, bool is_online) {
    if (is_lost(pub) && (pub->due_utc != 0 || is_online)) return POSTING_COLUMNS_STATE_NOT_SURE;
    return is_under_way(pub) ? POSTING_COLUMNS_STATE_SENDING : POSTING_COLUMNS_STATE_NONE;
}

static uint8_t state_of_call(const posting_content_state *content, const posting_content_pub *pub) {
    const bool asks = pub->due_utc == 0 && is_lost(pub);
    return posting_sheets_state_of_call(pub, asks && posting_book_online(content->pubs, pub->post_id) != NULL);
}

static uint8_t state_of_calls(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint8_t found = POSTING_COLUMNS_STATE_NONE;
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &content->pubs[slot];
        if (pub->used == 0u || memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (state_of_call(content, pub) == POSTING_COLUMNS_STATE_SENDING) return POSTING_COLUMNS_STATE_SENDING;
        if (state_of_call(content, pub) != POSTING_COLUMNS_STATE_NONE) found = POSTING_COLUMNS_STATE_NOT_SURE;
    }
    return found;
}

static bool is_held_there(const posting_sheets_viewer *viewer, uint8_t channel) {
    change_held_why why;
    if (viewer == NULL || viewer->goes.content == NULL) return false;
    why = change_held_by_channel(&viewer->goes.held, channel);
    return why != CHANGE_HELD_NOT && why != CHANGE_HELD_PAUSED;
}

static uint8_t state_of_wanted(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = posting_book_find_post(content->posts, post_id);
    if (slot >= POSTING_CONTENT_POSTS_CAP) return POSTING_COLUMNS_STATE_NONE;
    return content->posts[slot].state == EDITORIAL_POST_REJECTED_STATE ? POSTING_COLUMNS_STATE_POSTED : POSTING_COLUMNS_STATE_STILL_ONLINE;
}

uint8_t posting_sheets_state_message(const posting_book_answer *found, const posting_content_state *content, const posting_sheets_viewer *viewer) {
    if (found->out != POSTING_BOOK_OUT_ONLINE && found->out != POSTING_BOOK_OUT_LEAVING) return POSTING_COLUMNS_STATE_NONE;
    if (found->pub->deletion == POSTING_BOOK_DELETION_LOST) return POSTING_COLUMNS_STATE_NOT_SURE;
    if (found->is_unwanted == 0u && found->out == POSTING_BOOK_OUT_ONLINE) return state_of_wanted(content, found->pub->post_id);
    if (found->pub->deletion == POSTING_BOOK_DELETION_RUNS && !is_held_there(viewer, found->pub->channel)) return POSTING_COLUMNS_STATE_TAKEN_BACK;
    return POSTING_COLUMNS_STATE_STILL_ONLINE;
}

static posting_book_answer found_of_post(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t post_slot = posting_book_find_post(content->posts, post_id);
    posting_book_question asked = {.post_id = post_id};
    if (post_slot >= POSTING_CONTENT_POSTS_CAP) return (posting_book_answer){0};
    asked.channel = content->posts[post_slot].channel;
    return posting_book_out_of(content->pubs, &asked);
}

uint8_t posting_sheets_state_left(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], const posting_sheets_viewer *viewer) {
    const posting_book_answer found = found_of_post(content, post_id);
    if (found.pub == NULL) return POSTING_COLUMNS_STATE_NONE;
    return posting_sheets_state_message(&found, content, viewer);
}

bool posting_sheets_unwanted_online(const posting_columns_item *item, const posting_sheets_source *source) {
    posting_book_answer found;
    if (item->has_post_id == 0u || source->content == NULL) return false;
    found = found_of_post(source->content, item->post_id);
    if (found.pub == NULL || found.out != POSTING_BOOK_OUT_ONLINE || found.is_unwanted == 0u) return false;
    return found.pub->deletion != POSTING_BOOK_DELETION_RUNS || is_held_there(source->viewer, found.pub->channel);
}

static uint8_t state_of_stop(const posting_columns_item *item, const posting_sheets_source *source) {
    const goes_out_why why = posting_sheets_way_out(item, source);
    if (why == GOES_OUT_LATER) return POSTING_COLUMNS_STATE_PLANNED;
    if (source->viewer != NULL && goes_out_only_lacks_key(&source->viewer->goes, source->channel)) return POSTING_COLUMNS_STATE_NO_KEY;
    return why == GOES_OUT_OFF ? POSTING_COLUMNS_STATE_SWITCHED_OFF : POSTING_COLUMNS_STATE_NONE;
}

static bool is_taken_back(const posting_columns_item *item, const posting_sheets_source *source) {
    if (item->state == POSTING_COLUMNS_STATE_TAKEN_BACK) return true;
    return source->post_state == EDITORIAL_POST_WITHDRAWN_STATE || source->post_state == EDITORIAL_POST_REJECTED_STATE;
}

static uint8_t state_seen(const posting_columns_item *item, const posting_sheets_source *source) {
    static const uint8_t held[] = {POSTING_COLUMNS_STATE_WAITS, POSTING_COLUMNS_STATE_STOPPED, POSTING_COLUMNS_STATE_SWITCHED_OFF};
    uint8_t state;
    if (item->has_post_id == 0u || source->content == NULL) return POSTING_COLUMNS_STATE_NONE;
    state = state_of_calls(source->content, item->post_id);
    if (state != POSTING_COLUMNS_STATE_NONE) return state;
    state = posting_sheets_state_left(source->content, item->post_id, source->viewer);
    if (state == POSTING_COLUMNS_STATE_NOT_SURE || is_taken_back(item, source)) return state;
    state = POSTING_COLUMNS_STATE_NONE;
    if (memchr(held, item->state, sizeof held) != NULL && posting_sheets_way_out(item, source) == GOES_OUT_TOO_LONG) return POSTING_COLUMNS_STATE_TOO_LONG;
    return item->state == POSTING_COLUMNS_STATE_STOPPED ? state_of_stop(item, source) : state;
}

bool posting_sheets_note_state(posting_columns_item *item, const posting_sheets_source *source) {
    const uint8_t state = state_seen(item, source);
    if (state == POSTING_COLUMNS_STATE_NONE || state == item->state) return false;
    item->state = state;
    item->needs = (core_str_t){0};
    if (state != POSTING_COLUMNS_STATE_TOO_LONG && state != POSTING_COLUMNS_STATE_NO_KEY) item->step = (core_str_t){0};
    return true;
}

void posting_sheets_note_place(posting_columns_place *place, const posting_content_state *content) {
    const uint32_t slot = content == NULL ? POSTING_CONTENT_PUBS_CAP : posting_book_find_pub(content->pubs, place->item_id);
    uint8_t state;
    if (slot >= POSTING_CONTENT_PUBS_CAP) return;
    state = state_of_call(content, &content->pubs[slot]);
    if (state == POSTING_COLUMNS_STATE_NONE || state == place->state) return;
    place->state = state;
    place->says = (core_str_t){0};
}

const char *posting_sheets_says_left(const posting_columns_item *item, const posting_sheets_source *source) {
    uint8_t state;
    if (item->has_post_id == 0u || source->content == NULL || !is_taken_back(item, source)) return "";
    state = posting_sheets_state_left(source->content, item->post_id, source->viewer);
    if (state == POSTING_COLUMNS_STATE_POSTED) return "The old text is online. The new text was not approved.";
    return state == POSTING_COLUMNS_STATE_TAKEN_BACK ? "Its message is still on the channel until the channel has deleted it." : "";
}

posting_sheets_doubt posting_sheets_doubt_of(const posting_columns_item *item, const posting_sheets_source *source) {
    if (item->state != POSTING_COLUMNS_STATE_NOT_SURE || item->has_post_id == 0u || source->content == NULL) return POSTING_SHEETS_DOUBT_POST;
    if (state_of_calls(source->content, item->post_id) == POSTING_COLUMNS_STATE_NONE) {
        const bool is_deletion = posting_sheets_state_left(source->content, item->post_id, source->viewer) == POSTING_COLUMNS_STATE_NOT_SURE;
        if (!is_deletion) return POSTING_SHEETS_DOUBT_POST;
        return is_taken_back(item, source) ? POSTING_SHEETS_DOUBT_DELETION : POSTING_SHEETS_DOUBT_OLDER;
    }
    return posting_book_online(source->content->pubs, item->post_id) != NULL ? POSTING_SHEETS_DOUBT_CHANGE : POSTING_SHEETS_DOUBT_POST;
}

bool posting_sheets_old_is_online(const posting_columns_item *item, const posting_content_state *content) {
    if (item->state != POSTING_COLUMNS_STATE_NOT_SENT && item->state != POSTING_COLUMNS_STATE_SWITCHED_OFF) return false;
    if (item->has_post_id == 0u || content == NULL) return false;
    return posting_book_online(content->pubs, item->post_id) != NULL;
}

bool posting_sheets_is_change(const posting_columns_item *item, const posting_sheets_source *source) {
    const goes_out_plan plan = {.post_id = item->post_id, .channel = source->channel};
    if (source->viewer == NULL || source->viewer->goes.content == NULL || item->has_post_id == 0u) return false;
    return goes_out_is_change(&source->viewer->goes, &plan);
}

_Static_assert(POSTING_COLUMNS_STATE_COUNT == 26, "every posting_columns state has a tone shape");

uint16_t posting_sheets_state_shape(uint8_t state) {
    static const uint8_t bad[] = {POSTING_COLUMNS_STATE_NOT_SURE, POSTING_COLUMNS_STATE_NOT_SENT, POSTING_COLUMNS_STATE_STOPPED,
                                  POSTING_COLUMNS_STATE_TOO_LATE, POSTING_COLUMNS_STATE_NEEDS_HELP, POSTING_COLUMNS_STATE_STILL_ONLINE};
    static const uint8_t asks[] = {POSTING_COLUMNS_STATE_NEEDS_YES, POSTING_COLUMNS_STATE_BY_HAND, POSTING_COLUMNS_STATE_NO_ADDRESS,
                                   POSTING_COLUMNS_STATE_NEEDS_NEW_YES, POSTING_COLUMNS_STATE_NO_TEXT, POSTING_COLUMNS_STATE_TOO_LONG,
                                   POSTING_COLUMNS_STATE_NO_KEY};
    if (state == POSTING_COLUMNS_STATE_NONE || state > POSTING_COLUMNS_STATE_COUNT) return 0u;
    if (memchr(bad, state, sizeof bad) != NULL) return POSTING_SHEETS_SHAPE_STATE_BAD;
    if (memchr(asks, state, sizeof asks) != NULL) return POSTING_SHEETS_SHAPE_STATE_ASKS;
    return POSTING_SHEETS_SHAPE_STATE_CALM;
}

void posting_sheets_put_state_row(rows *builder, uint8_t state) {
    const uint16_t shape = posting_sheets_state_shape(state);
    const char *word = posting_columns_state_word(state);
    const char *shown = posting_columns_state_short(state);
    if (shape == 0u || word == NULL || shown == NULL) return;
    rows_begin(builder, shape);
    rows_text(builder, POSTING_SHEETS_LINE_KEY_ID, core_str_from_cstr(word));
    rows_text(builder, POSTING_SHEETS_LINE_KEY_TEXT, core_str_from_cstr(shown));
}
