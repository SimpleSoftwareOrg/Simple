#include "systems/posting/editorial/switch_source/tests/switch_source_kit.h"

#include <string.h>

#include "rt/require.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"
#include "systems/posting/shared/switch_list/switch_list.h"
#include "systems/posting/editorial/switch_source/switch_source.h"

static posting_content_state switch_source_kit_fixture;
static posting_alerts_state switch_source_kit_alerts;
static rules_state switch_source_kit_rules;
static publications_channel switch_source_kit_channels[EDITORIAL_CHANNELS_MAX];

posting_content_state *switch_source_kit_state(void) {
    return &switch_source_kit_fixture;
}

void switch_source_kit_clear(void) {
    memset(&switch_source_kit_fixture, 0, sizeof switch_source_kit_fixture);
    memset(switch_source_kit_channels, 0, sizeof switch_source_kit_channels);
    posting_alerts_init(&switch_source_kit_alerts);
    rules_state_init(&switch_source_kit_rules);
}

void switch_source_kit_id(uint8_t out[POSTING_BOOK_ID_BYTES], uint8_t mark) {
    memset(out, 0, POSTING_BOOK_ID_BYTES);
    out[0] = mark;
}

static void switch_source_kit_fill_ids(posting_route_ids *ids, uint8_t channel, const char *value) {
    const size_t size = strlen(value);
    uint8_t length = 0;
    *ids = (posting_route_ids){0};
    if (size > POSTING_ROUTE_ID_BYTES) return;
    memcpy(&length, &size, 1u);
    ids->present = 1u;
    ids->channel = channel;
    if (length == 0u) return;
    ids->count = 1u;
    ids->items[0].kind = 1u;
    ids->items[0].len = length;
    memcpy(ids->items[0].value, value, length);
}

static void switch_source_kit_route_ids(posting_content_state *state, uint8_t channel) {
    switch_source_kit_fill_ids(&state->places.channel_route_ids[channel - 1u], channel, "place");
}

void switch_source_kit_place(uint8_t channel, const char *value) {
    posting_content_state *state = switch_source_kit_state();
    if (channel == 0u || channel > POSTING_CONTENT_CHANNELS_CAP) return;
    switch_source_kit_fill_ids(&state->places.channel_route_ids[channel - 1u], channel, value);
}

void switch_source_kit_account(uint8_t channel, uint8_t account) {
    posting_content_state *state = switch_source_kit_state();
    if (channel == 0u || channel > POSTING_CONTENT_CHANNELS_CAP) return;
    state->places.channel_account[channel - 1u] = account;
}

void switch_source_kit_route_place(uint8_t channel, const char *value) {
    posting_content_state *state = switch_source_kit_state();
    if (channel == 0u || channel > POSTING_CONTENT_CHANNELS_CAP) return;
    state->places.routes[0] = (posting_route_row){.route_id = 1u, .channel = channel, .brand = 1u, .kind_mask = 15u,
                                                  .enabled = 1u, .lang = {'e', 'n'}, .used = 1u};
    switch_source_kit_fill_ids(&state->places.route_slot_ids[0], channel, value);
    state->places.route_slot_ids[0].route_id = 1u;
}

void switch_source_kit_pub_sent(posting_content_pub *pub) {
    posting_content_state *state;
    if (pub == NULL) return;
    state = switch_source_kit_state();
    if (pub->channel == 0u || pub->channel > POSTING_CONTENT_CHANNELS_CAP) return;
    pub->sent.place = state->places.channel_route_ids[pub->channel - 1u];
    pub->sent.place.is_test = state->places.channel_account[pub->channel - 1u] == POSTING_ROUTE_ACCOUNT_TEST ? 1u : 0u;
    pub->sent.known |= POSTING_BOOK_SENT_PLACE;
}

static void switch_source_kit_fill_channel(posting_content_channel *row, uint8_t channel, uint8_t mode,
                                            uint16_t flags) {
    row->has_desc = 1u;
    row->has_set = 1u;
    row->mode = mode;
    row->enabled = 1u;
    row->desc.mode = mode;
    row->desc.flags = flags;
    row->desc.service = 1u;
    row->desc.channel = channel;
    row->desc.enabled = 1u;
    row->desc.text_max_chars = 2200u;
    row->desc.caption_max_chars = 1024u;
    row->desc.image_max = 4u;
    row->desc.langs[0] = 'e';
    row->desc.langs[1] = 'n';
}

void switch_source_kit_channel(uint8_t channel, uint8_t mode, uint16_t flags) {
    posting_content_state *state = switch_source_kit_state();
    switch_source_kit_fill_channel(&state->channels[channel - 1u], channel, mode, flags);
    switch_source_kit_channels[channel - 1u] = (publications_channel){.channel = channel, .mode = mode,
                                                                    .enabled = 1u, .has_desc = 1u};
    switch_source_kit_route_ids(state, channel);
}

void switch_source_kit_enable(uint8_t channel, uint8_t enabled) {
    posting_content_state *state = switch_source_kit_state();
    state->channels[channel - 1u].enabled = enabled;
    state->channels[channel - 1u].desc.enabled = enabled;
    switch_source_kit_channels[channel - 1u].enabled = enabled;
}

void switch_source_kit_limits(uint8_t channel, uint32_t text_max, uint32_t caption_max) {
    posting_content_state *state = switch_source_kit_state();
    state->channels[channel - 1u].desc.text_max_chars = text_max;
    state->channels[channel - 1u].desc.caption_max_chars = caption_max;
}

void switch_source_kit_forbid(const char *word) {
    const size_t length = strlen(word);
    rigor_require(rules_apply_term_add(&switch_source_kit_rules, (const uint8_t *)word, length) == RULES_OK);
}

void switch_source_kit_key_missing(void) {
    switch_source_kit_fixture.channels[0].desc.service = 1u;
    switch_source_kit_alerts.keys[POSTING_KEYS_TELEGRAM_BOT_LIVE - 1u].state = POSTING_ALERTS_KEY_MISSING;
}

void switch_source_kit_key_there(void) {
    switch_source_kit_fixture.channels[0].desc.service = 1u;
    switch_source_kit_alerts.keys[POSTING_KEYS_TELEGRAM_BOT_LIVE - 1u].state = POSTING_ALERTS_KEY_THERE;
}

void switch_source_kit_off(uint8_t channel, bool is_on) {
    posting_alerts_note_switch(&switch_source_kit_alerts, channel, is_on);
}

void switch_source_kit_pause(uint8_t channel, int64_t now_utc, uint32_t seconds) {
    posting_stops_pause(&switch_source_kit_alerts.stops, channel, now_utc * 1000000, seconds);
}

void switch_source_kit_stop(uint8_t channel, int64_t now_utc) {
    uint8_t subject[POSTING_BOOK_ID_BYTES];
    posting_alert_raise_req request;
    posting_alerts_channel_id(channel, subject);
    request = (posting_alert_raise_req){.subject = subject, .time_us = now_utc * 1000000,
                                        .kind = POSTING_ALERT_CHANNEL_HALTED, .channel = channel, .reason = 1u};
    posting_alerts_raise(&switch_source_kit_alerts, &request);
}

void switch_source_kit_quiet_day(int32_t local_day, uint64_t order) {
    posting_last_look_date_quiet(&switch_source_kit_fixture.last_look, local_day, order);
}

static posting_content_post *switch_source_kit_empty_post(void) {
    posting_content_state *state = switch_source_kit_state();
    for (uint32_t slot = 0; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        if (state->posts[slot].used == 0u) return &state->posts[slot];
    }
    return NULL;
}

static void switch_source_kit_fill_post(posting_content_post *post, uint8_t mark, uint8_t channel) {
    switch_source_kit_id(post->post_id, mark);
    posting_approval_mark_no_event(post->event_id);
    post->used = 1u;
    post->revision = 1u;
    post->channel = channel;
    post->brand = 1u;
    post->kind = 1u;
    post->state = POSTING_BOOK_POST_APPROVED;
    post->lang[0] = 'e';
    post->lang[1] = 'n';
    post->text[0] = 'T';
    post->text[1] = 'e';
    post->text[2] = 'x';
    post->text[3] = 't';
    post->text_bytes = 4u;
}

posting_content_post *switch_source_kit_post(uint8_t mark, uint8_t channel) {
    posting_content_state *state = switch_source_kit_state();
    posting_content_post *post = switch_source_kit_empty_post();
    if (post == NULL) return NULL;
    *post = (posting_content_post){0};
    switch_source_kit_fill_post(post, mark, channel);
    state->next_order += 1u;
    post->order = state->next_order;
    return post;
}

static posting_content_pub *switch_source_kit_empty_pub(void) {
    posting_content_state *state = switch_source_kit_state();
    for (uint32_t slot = 0; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        if (state->pubs[slot].used == 0u) return &state->pubs[slot];
    }
    return NULL;
}

posting_content_pub *switch_source_kit_pub(uint8_t mark, const posting_content_post *post) {
    posting_content_state *state = switch_source_kit_state();
    posting_content_pub *pub = switch_source_kit_empty_pub();
    if (pub == NULL) return NULL;
    *pub = (posting_content_pub){0};
    switch_source_kit_id(pub->pub_id, mark);
    memcpy(pub->post_id, post->post_id, POSTING_BOOK_ID_BYTES);
    pub->used = 1u;
    pub->revision = post->revision;
    pub->channel = post->channel;
    pub->mode = POSTING_BOOK_MODE_API;
    pub->state = POSTING_BOOK_PUB_DUE;
    pub->due_utc = 2000;
    state->next_order += 1u;
    pub->order = state->next_order;
    return pub;
}

bool switch_source_kit_approve(posting_book_post *post, uint8_t form) {
    posting_content_state *state = switch_source_kit_state();
    posting_content_approval found;
    post->has_approval = 0u;
    post->state = POSTING_BOOK_POST_APPROVED;
    if (!posting_content_approval_of(state, post->post_id, &found) || found.has_hash == 0u) return false;
    memcpy(post->approved_hash, found.hash, POSTING_BOOK_HASH_BYTES);
    memcpy(post->approved_around, found.around, POSTING_BOOK_AROUND_BYTES);
    post->approved_button = found.current;
    post->button_known = 1u;
    post->approval_form = form;
    post->setup = (posting_route_setup){.route = found.route};
    post->has_approval = 1u;
    post->state = POSTING_BOOK_POST_APPROVED;
    if (!posting_content_approval_of(state, post->post_id, &found)) return false;
    if (form == PC_FORM_SEND) return found.send_why == POSTING_APPROVAL_OK;
    return found.edit_why == POSTING_APPROVAL_OK;
}

static bool switch_source_kit_refuses(const void *rules, core_str_t text, uint8_t channel) {
    (void)rules;
    (void)text;
    (void)channel;
    return rules_refuse_text(&switch_source_kit_rules, text, channel);
}

goes_out_facts switch_source_kit_goes(int64_t now_utc) {
    return (goes_out_facts){.content = &switch_source_kit_fixture, .rules = &switch_source_kit_rules,
                            .refuses = switch_source_kit_refuses,
                            .held = {.alerts = &switch_source_kit_alerts, .channels = switch_source_kit_channels, .now_utc = now_utc},
                            .keys_gone = goes_out_keys_gone(&switch_source_kit_alerts)};
}

bool switch_source_kit_call(uint8_t channel, int64_t now_utc, uint32_t place, switch_list_item *out) {
    const goes_out_facts goes = switch_source_kit_goes(now_utc);
    const switch_source_facts facts = {.goes = &goes, .channel = channel};
    return switch_source_read(&facts, place, out);
}
