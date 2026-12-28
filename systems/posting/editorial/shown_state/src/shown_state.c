#include <string.h>

#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/shown_state/shown_state.h"

static bool is_under_way(const posting_content_pub *pub) {
    if (pub->change == POSTING_BOOK_CHANGE_CALL_OUT) return true;
    return pub->sent.is_under_way != 0u && (pub->state == EDITORIAL_PUB_DUE_STATE || pub->state == EDITORIAL_PUB_IN_FLIGHT_STATE);
}

static bool is_lost(const posting_content_pub *pub) {
    if (pub->is_lost != 0u || pub->state == EDITORIAL_PUB_UNKNOWN_STATE) return true;
    return pub->state == EDITORIAL_PUB_WAITS_PERSON_STATE && pub->wait_reason == EDITORIAL_WAIT_UNKNOWN;
}

uint8_t shown_state_of_call(const posting_content_pub *pub, bool is_online) {
    if (is_lost(pub) && (pub->due_utc != 0 || is_online)) return POSTING_COLUMNS_STATE_NOT_SURE;
    return is_under_way(pub) ? POSTING_COLUMNS_STATE_SENDING : POSTING_COLUMNS_STATE_NONE;
}

static uint8_t state_of_call(const posting_content_state *content, const posting_content_pub *pub) {
    const bool asks = pub->due_utc == 0 && is_lost(pub);
    return shown_state_of_call(pub, asks && posting_book_online(content->pubs, pub->post_id) != NULL);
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

static bool own_send_failed(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t found = posting_book_find_post(content->posts, post_id);
    if (found >= POSTING_CONTENT_POSTS_CAP) return false;
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &content->pubs[slot];
        if (pub->used == 0u || pub->revision != content->posts[found].revision || pub->channel != content->posts[found].channel) continue;
        if (memcmp(pub->post_id, post_id, EDITORIAL_ID_BYTES) == 0) return pub->state == EDITORIAL_PUB_FAILED_STATE;
    }
    return false;
}

static bool is_held_there(const goes_out_facts *goes, uint8_t channel) {
    change_held_why why;
    if (goes == NULL || goes->content == NULL) return false;
    why = change_held_by_channel(&goes->held, channel);
    return why != CHANGE_HELD_NOT && why != CHANGE_HELD_PAUSED;
}

static uint8_t state_of_wanted(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t slot = posting_book_find_post(content->posts, post_id);
    if (slot >= POSTING_CONTENT_POSTS_CAP) return POSTING_COLUMNS_STATE_NONE;
    return content->posts[slot].state == EDITORIAL_POST_REJECTED_STATE ? POSTING_COLUMNS_STATE_POSTED : POSTING_COLUMNS_STATE_STILL_ONLINE;
}

uint8_t shown_state_of_message(const posting_book_answer *found, const posting_content_state *content, const goes_out_facts *goes) {
    if (found->out != POSTING_BOOK_OUT_ONLINE && found->out != POSTING_BOOK_OUT_LEAVING) return POSTING_COLUMNS_STATE_NONE;
    if (found->pub->deletion == POSTING_BOOK_DELETION_LOST) return POSTING_COLUMNS_STATE_NOT_SURE;
    if (found->is_unwanted == 0u && found->out == POSTING_BOOK_OUT_ONLINE) return state_of_wanted(content, found->pub->post_id);
    if (found->pub->deletion == POSTING_BOOK_DELETION_RUNS && !is_held_there(goes, found->pub->channel)) return POSTING_COLUMNS_STATE_TAKEN_BACK;
    return POSTING_COLUMNS_STATE_STILL_ONLINE;
}

static posting_book_answer found_of_post(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const uint32_t post_slot = posting_book_find_post(content->posts, post_id);
    posting_book_question asked = {.post_id = post_id};
    if (post_slot >= POSTING_CONTENT_POSTS_CAP) return (posting_book_answer){0};
    asked.channel = content->posts[post_slot].channel;
    return posting_book_out_of(content->pubs, &asked);
}

uint8_t shown_state_left(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES], const goes_out_facts *goes) {
    const posting_book_answer found = found_of_post(content, post_id);
    if (found.pub == NULL) return POSTING_COLUMNS_STATE_NONE;
    return shown_state_of_message(&found, content, goes);
}

bool shown_state_unwanted_online(const posting_columns_item *item, const shown_state_facts *facts) {
    posting_book_answer found;
    if (item->has_post_id == 0u || facts->content == NULL) return false;
    found = found_of_post(facts->content, item->post_id);
    if (found.pub == NULL || found.out != POSTING_BOOK_OUT_ONLINE || found.is_unwanted == 0u) return false;
    return found.pub->deletion != POSTING_BOOK_DELETION_RUNS || is_held_there(facts->goes, found.pub->channel);
}

static uint8_t state_of_stop(const posting_columns_item *item, const shown_state_facts *facts) {
    const goes_out_why why = shown_state_way_out(item, facts);
    if (why == GOES_OUT_LATER) return POSTING_COLUMNS_STATE_PLANNED;
    if (facts->goes != NULL && goes_out_only_lacks_key(facts->goes, facts->channel)) return POSTING_COLUMNS_STATE_NO_KEY;
    return why == GOES_OUT_OFF ? POSTING_COLUMNS_STATE_SWITCHED_OFF : POSTING_COLUMNS_STATE_NONE;
}

bool shown_state_is_taken_back(const posting_columns_item *item, const shown_state_facts *facts) {
    if (item->state == POSTING_COLUMNS_STATE_TAKEN_BACK) return true;
    return facts->post_state == EDITORIAL_POST_WITHDRAWN_STATE || facts->post_state == EDITORIAL_POST_REJECTED_STATE;
}

static uint8_t state_of_waiting(const posting_columns_item *item, const shown_state_facts *facts) {
    static const uint8_t held[] = {POSTING_COLUMNS_STATE_WAITS, POSTING_COLUMNS_STATE_STOPPED, POSTING_COLUMNS_STATE_SWITCHED_OFF};
    if (memchr(held, item->state, sizeof held) != NULL && shown_state_way_out(item, facts) == GOES_OUT_TOO_LONG) return POSTING_COLUMNS_STATE_TOO_LONG;
    if (item->state == POSTING_COLUMNS_STATE_WAITS && own_send_failed(facts->content, item->post_id)) return POSTING_COLUMNS_STATE_NOT_SENT;
    return item->state == POSTING_COLUMNS_STATE_STOPPED ? state_of_stop(item, facts) : POSTING_COLUMNS_STATE_NONE;
}

static uint8_t state_seen(const posting_columns_item *item, const shown_state_facts *facts) {
    uint8_t state;
    if (item->has_post_id == 0u || facts->content == NULL) return POSTING_COLUMNS_STATE_NONE;
    state = state_of_calls(facts->content, item->post_id);
    if (state != POSTING_COLUMNS_STATE_NONE) return state;
    state = shown_state_left(facts->content, item->post_id, facts->goes);
    if (state == POSTING_COLUMNS_STATE_NOT_SURE || shown_state_is_taken_back(item, facts)) return state;
    return state_of_waiting(item, facts);
}

bool shown_state_note(posting_columns_item *item, const shown_state_facts *facts) {
    const uint8_t state = state_seen(item, facts);
    if (state == POSTING_COLUMNS_STATE_NONE || state == item->state) return false;
    if (item->state == POSTING_COLUMNS_STATE_WAITS && state == POSTING_COLUMNS_STATE_NOT_SENT) {
        item->state = state;
        return true;
    }
    item->state = state;
    item->needs = (core_str_t){0};
    if (state != POSTING_COLUMNS_STATE_TOO_LONG && state != POSTING_COLUMNS_STATE_NO_KEY) item->step = (core_str_t){0};
    return true;
}

void shown_state_put_reason(posting_columns_item *item, const shown_state_facts *facts) {
    held_words_row row;
    if (item->needs.len > 0u || item->has_post_id == 0u || facts->content == NULL) return;
    if (item->state != POSTING_COLUMNS_STATE_WAITS && item->state != POSTING_COLUMNS_STATE_NOT_SENT) return;
    row = held_words_of_post(facts->content, item->post_id);
    if (row != HELD_WORDS_NOTHING) item->needs = core_str_from_cstr(held_words_step_of(row).reason);
}

static uint8_t state_of_stopped_place(const posting_content_pub *pub, const posting_content_state *content, const goes_out_facts *goes) {
    posting_columns_item item = {.has_post_id = 1u, .leaves = pub->due_utc};
    const shown_state_facts facts = {.goes = goes, .content = content, .channel = pub->channel};
    memcpy(item.post_id, pub->post_id, EDITORIAL_ID_BYTES);
    if (shown_state_way_out(&item, &facts) == GOES_OUT_TOO_LONG) return POSTING_COLUMNS_STATE_TOO_LONG;
    return state_of_stop(&item, &facts);
}

void shown_state_note_place(posting_columns_place *place, const posting_content_state *content, const goes_out_facts *goes) {
    const uint32_t slot = content == NULL ? POSTING_CONTENT_PUBS_CAP : posting_book_find_pub(content->pubs, place->item_id);
    uint8_t state;
    if (slot >= POSTING_CONTENT_PUBS_CAP) return;
    state = state_of_call(content, &content->pubs[slot]);
    if (state == POSTING_COLUMNS_STATE_NONE && place->state == POSTING_COLUMNS_STATE_STOPPED) {
        state = state_of_stopped_place(&content->pubs[slot], content, goes);
    }
    if (state == POSTING_COLUMNS_STATE_NONE || state == place->state) return;
    place->state = state;
    place->says = (core_str_t){0};
}

shown_state_doubt shown_state_doubt_of(const posting_columns_item *item, const shown_state_facts *facts) {
    if (item->state != POSTING_COLUMNS_STATE_NOT_SURE || item->has_post_id == 0u || facts->content == NULL) return SHOWN_STATE_DOUBT_POST;
    if (state_of_calls(facts->content, item->post_id) == POSTING_COLUMNS_STATE_NONE) {
        const bool is_deletion = shown_state_left(facts->content, item->post_id, facts->goes) == POSTING_COLUMNS_STATE_NOT_SURE;
        if (!is_deletion) return SHOWN_STATE_DOUBT_POST;
        return shown_state_is_taken_back(item, facts) ? SHOWN_STATE_DOUBT_DELETION : SHOWN_STATE_DOUBT_OLDER;
    }
    return posting_book_online(facts->content->pubs, item->post_id) != NULL ? SHOWN_STATE_DOUBT_CHANGE : SHOWN_STATE_DOUBT_POST;
}

bool shown_state_old_is_online(const posting_columns_item *item, const posting_content_state *content) {
    if (item->state != POSTING_COLUMNS_STATE_NOT_SENT && item->state != POSTING_COLUMNS_STATE_SWITCHED_OFF) return false;
    if (item->has_post_id == 0u || content == NULL) return false;
    return posting_book_online(content->pubs, item->post_id) != NULL;
}
