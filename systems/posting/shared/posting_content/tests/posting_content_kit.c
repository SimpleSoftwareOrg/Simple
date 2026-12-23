#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

#include <stdio.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

enum { KIT_EVENT_BRAND = 1 };
enum { KIT_RULES = 60 };

calendar_event_set posting_content_kit_event_fact(const uint8_t event_id[CALENDAR_ID_BYTES], int64_t start_utc) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + 7200, .brand = KIT_EVENT_BRAND,
                                .status = POSTING_CONTENT_STATUS_PUBLISHED};
    memcpy(event.event_id, event_id, CALENDAR_ID_BYTES);
    return event;
}

bool posting_content_kit_misses_event(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    static posting_content_approval found;
    if (!posting_content_approval_of(state, post_id, &found)) return false;
    return found.event_why == POSTING_APPROVAL_EVENT_GONE || found.event_why == POSTING_APPROVAL_EVENT_UNKNOWN;
}

bool posting_content_kit_hash(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                              uint8_t out_hash[EDITORIAL_HASH_BYTES]) {
    static posting_content_approval found;
    memset(out_hash, 0, EDITORIAL_HASH_BYTES);
    if (!posting_content_approval_of(state, post_id, &found)) return false;
    memcpy(out_hash, found.hash, EDITORIAL_HASH_BYTES);
    return found.has_hash != 0;
}

editorial_approve_wanted posting_content_kit_approve_wanted(const posting_content_state *state,
                                                            const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    editorial_approve_wanted wanted = {.revision = 1, .person = 9, .actor = EDITORIAL_ORIGIN_PERSON};
    memcpy(wanted.post_id, post_id, EDITORIAL_ID_BYTES);
    (void)posting_content_kit_hash(state, post_id, wanted.content_hash);
    return wanted;
}

bool posting_content_kit_hex(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                             char out_hex[65]) {
    static posting_content_approval found;
    uint8_t hash[EDITORIAL_HASH_BYTES];
    bool held = posting_content_approval_of(state, post_id, &found) && found.has_hash != 0;
    if (!held) memset(&found, 0, sizeof found);
    posting_book_shown_hash(&found, hash);
    for (size_t index = 0; index < sizeof hash; index++) {
        (void)snprintf(out_hex + index * 2u, 3, "%02x", hash[index]);
    }
    return held;
}

static uint32_t kit_event_slot(const posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]) {
    uint32_t slot = pc_find_event(state, event_id);
    for (uint32_t index = 0; slot == PC_NO_SLOT && index < POSTING_CONTENT_EVENTS_CAP; index++) {
        if (state->events[index].used == 0) slot = index;
    }
    return slot;
}

bool posting_content_kit_event(posting_content_state *state, const uint8_t event_id[CALENDAR_ID_BYTES],
                               int64_t start_utc) {
    uint32_t slot = kit_event_slot(state, event_id);
    posting_content_event *event;
    if (slot == PC_NO_SLOT) return false;
    event = &state->events[slot];
    event->used = 1;
    memcpy(event->event_id, event_id, CALENDAR_ID_BYTES);
    if (event->has_core != 0) return true;
    event->has_core = 1;
    event->start_utc = start_utc;
    event->end_utc = start_utc + 7200;
    event->brand = KIT_EVENT_BRAND;
    event->status = POSTING_CONTENT_STATUS_PUBLISHED;
    return true;
}

bool posting_content_kit_rule(posting_content_state *state, uint8_t channel, const char lang[EDITORIAL_LANG_BYTES]) {
    posting_route_subject subject = {.channel = channel, .brand = KIT_EVENT_BRAND, .is_named = 1, .lang = {lang[0], lang[1]}};
    posting_route_row rule = {.route_id = KIT_RULES, .channel = channel, .kind_mask = 15, .enabled = 1, .used = 1,
                              .lang = {lang[0], lang[1]}};
    posting_route_applied found;
    if (posting_route_apply(&state->places, &subject, &found) && found.has_route != 0) return true;
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        posting_route_row *row = &state->places.routes[index];
        if (row->used != 0) continue;
        *row = rule;
        row->route_id += channel;
        return true;
    }
    return false;
}

bool posting_content_kit_post(posting_content_state *state, const editorial_post_drafted *fact, const char *text) {
    uint32_t slot = pc_find_post(state, fact->post_id);
    posting_content_post *post;
    for (uint32_t index = 0; slot == PC_NO_SLOT && index < POSTING_CONTENT_POSTS_CAP; index++) {
        if (state->posts[index].used == 0) slot = index;
    }
    if (slot == PC_NO_SLOT || fact->text_bytes > EDITORIAL_TEXT_MAX) return false;
    post = &state->posts[slot];
    *post = (posting_content_post){.event_start_utc = fact->event_start_utc, .revision = fact->revision,
                                   .text_bytes = fact->text_bytes, .channel = fact->channel, .brand = fact->brand,
                                   .kind = fact->kind, .image_count = fact->image_count,
                                   .lang = {fact->lang[0], fact->lang[1]}, .state = EDITORIAL_POST_DRAFT, .used = 1};
    memcpy(post->post_id, fact->post_id, EDITORIAL_ID_BYTES);
    memcpy(post->event_id, fact->event_id, EDITORIAL_ID_BYTES);
    memcpy(post->images, fact->images, EDITORIAL_IMAGES_BYTES);
    if (fact->text_bytes > 0) memcpy(post->text, text, fact->text_bytes);
    return posting_content_kit_rule(state, fact->channel, fact->lang);
}

bool posting_content_kit_approve(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    posting_content_approval found;
    if (!posting_content_approval_of(state, post_id, &found) || found.has_hash == 0) return false;
    pc_take_approval(state, pc_find_post(state, post_id), found.hash);
    return true;
}

static bool kit_hold_event(posting_content_state *state, posting_content_post *post) {
    uint32_t event_slot = pc_find_event(state, post->event_id);
    if (event_slot == PC_NO_SLOT) {
        posting_approval_mark_no_event(post->event_id);
        return true;
    }
    if (!posting_content_kit_event(state, post->event_id, 1800007200)) return false;
    state->events[event_slot].status = POSTING_CONTENT_STATUS_PUBLISHED;
    post->event_start_utc = state->events[event_slot].start_utc;
    return posting_content_kit_rule(state, post->channel, post->lang);
}

void posting_content_kit_sent_here(posting_content_state *state) {
    for (uint32_t slot = 0; slot < POSTING_BOOK_PUBS; slot++) {
        posting_content_pub *pub = &state->pubs[slot];
        static posting_content_approval found;
        posting_book_words words = {0};
        if (pub->used == 0 || posting_book_sent_place(pub) != NULL) continue;
        if (!posting_content_approval_of(state, pub->post_id, &found)) continue;
        words.place = posting_route_ids_for(&state->places, &found.subject);
        words.is_test = pc_is_test(state, pub->channel);
        if (words.place != NULL) posting_book_fill_sent(&pub->sent, &words);
    }
}

bool posting_content_kit_approve_held(posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t slot = pc_find_post(state, post_id);
    posting_content_post *post;
    uint8_t post_state;
    uint8_t has_approval;
    if (slot == PC_NO_SLOT) return false;
    post = &state->posts[slot];
    post_state = post->state;
    has_approval = post->has_approval;
    if (!kit_hold_event(state, post) || !posting_content_kit_approve(state, post_id)) return false;
    post->state = post_state;
    post->has_approval = has_approval;
    posting_content_kit_sent_here(state);
    return true;
}
