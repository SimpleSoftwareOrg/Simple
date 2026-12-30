#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"

#include <string.h>

#include "rt/require.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

static char show_kit_long_text[8193];
static char show_kit_long_url[64];

static uint8_t show_kit_u8(size_t value, size_t limit) {
    uint8_t out = 0u;
    size_t bounded = value <= limit ? value : limit;
    if (bounded <= UINT8_MAX) memcpy(&out, &bounded, sizeof out);
    return out;
}

static uint16_t show_kit_u16(size_t value, size_t limit) {
    uint16_t out = 0u;
    size_t bounded = value <= limit ? value : limit;
    if (bounded <= UINT16_MAX) memcpy(&out, &bounded, sizeof out);
    return out;
}

static void show_kit_copy_text(char *dst, uint8_t *len_out, size_t cap, const char *text) {
    size_t len = text == NULL ? 0u : strlen(text);
    uint8_t safe = show_kit_u8(len, cap);
    *len_out = safe;
    if (safe > 0u) memcpy(dst, text, safe);
}

static void show_kit_set_route_id(posting_route_ids *ids, uint8_t slot, uint8_t kind, const char *value) {
    size_t len = strlen(value);
    uint8_t safe = show_kit_u8(len, POSTING_ROUTE_ID_BYTES);
    ids->items[slot].kind = kind;
    ids->items[slot].len = safe;
    memcpy(ids->items[slot].value, value, safe);
}

static void show_kit_set_place(uint8_t channel, const char *chat, const char *base) {
    posting_route_ids *ids = &posting_view_bench_content()->places.channel_route_ids[channel - 1u];
    memset(ids, 0, sizeof *ids);
    ids->present = 1u;
    ids->channel = channel;
    show_kit_set_route_id(ids, 0u, EDITORIAL_ROUTE_ID_CHAT, chat);
    if (base != NULL) show_kit_set_route_id(ids, 1u, EDITORIAL_ROUTE_ID_OTHER, base);
    ids->count = base != NULL ? 2u : 1u;
}

static void show_kit_set_rule(uint8_t channel, const char *lang) {
    posting_route_row *row = &posting_view_bench_content()->places.routes[0];
    *row = (posting_route_row){.route_id = 1u, .channel = channel, .brand = 1u, .kind_mask = 15u,
                               .enabled = 1u, .lang = {lang[0], lang[1]}, .used = 1u};
}

static void show_kit_set_channel(uint8_t mode, uint16_t flags, uint8_t image_min, uint8_t image_max) {
    posting_content_channel *meta = &posting_view_bench_content()->channels[POSTING_VIEW_SHOW_KIT_CHAN - 1u];
    drafting_channel *named = &posting_view_bench_drafting()->channels[POSTING_VIEW_SHOW_KIT_CHAN - 1u];
    meta->has_desc = 1u;
    meta->has_set = 1u;
    meta->mode = mode;
    meta->enabled = 1u;
    meta->desc = (editorial_channel_desc){.channel = POSTING_VIEW_SHOW_KIT_CHAN, .mode = mode, .service = 0u,
                                          .enabled = 1u, .flags = flags, .image_min = image_min,
                                          .image_max = image_max, .media_formats = EDITORIAL_MEDIA_ANY};
    posting_view_bench_pubs()->channels[POSTING_VIEW_SHOW_KIT_CHAN - 1u].channel = POSTING_VIEW_SHOW_KIT_CHAN;
    posting_view_bench_pubs()->channels[POSTING_VIEW_SHOW_KIT_CHAN - 1u].enabled = 1u;
    named->used = 1u;
    named->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    show_kit_copy_text(named->name, &named->name_bytes, EDITORIAL_CHANNEL_NAME_MAX, "news");
}

static void show_kit_set_zone_and_base(void) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    rules_cadence_set rhythm = {.lead_s = 3600u, .max_per_day = 1u, .channel = POSTING_VIEW_SHOW_KIT_CHAN, .pref_hour = 9u};
    posting_content_state *content = posting_view_bench_content();
    rigor_require(rules_apply_zone(posting_view_bench_rules(), &zone) == RULES_OK);
    rigor_require(rules_apply_cadence(posting_view_bench_rules(), &rhythm) == RULES_OK);
    content->has_zone = 1u;
    content->has_image_base = 1u;
    content->image_base_bytes = show_kit_u16(strlen("https://cdn.example.test/img/"), POSTING_CONTENT_IMAGE_BASE_MAX);
    memcpy(content->image_base, "https://cdn.example.test/img/", content->image_base_bytes);
}

void posting_view_show_kit_again(posting_view_bench *bench) {
    posting_view_bench_reset_facts(bench);
    show_kit_set_zone_and_base();
    show_kit_set_channel(EDITORIAL_MODE_API, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 0u, 4u);
    show_kit_set_rule(POSTING_VIEW_SHOW_KIT_CHAN, "en");
    show_kit_set_place(POSTING_VIEW_SHOW_KIT_CHAN, "-1001234567890", "https://venue.example.test/");
    posting_alerts_note_switch(posting_view_bench_alerts(), POSTING_VIEW_SHOW_KIT_CHAN, true);
}

bool posting_view_show_kit_open(posting_view_bench *bench) {
    if (!posting_view_bench_open(bench)) return false;
    posting_view_show_kit_again(bench);
    return true;
}

static void show_kit_seed_event(uint8_t status, int64_t start_after_s, const char *title, const char *slug) {
    posting_content_event *event = &posting_view_bench_content()->events[0];
    memset(event, 0, sizeof *event);
    posting_view_bench_id(event->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    event->used = 1u;
    event->has_core = 1u;
    event->brand = 1u;
    event->status = status;
    event->start_utc = POSTING_VIEW_SHOW_KIT_NOW + start_after_s;
    event->end_utc = event->start_utc + 7200;
    if (title != NULL) {
        event->has_name = 1u;
        show_kit_copy_text(event->name, &event->name_len, POSTING_EVENT_BOOK_NAME_MAX, title);
    }
    if (slug != NULL) show_kit_copy_text(event->slug, &event->slug_len, POSTING_EVENT_BOOK_NAME_MAX, slug);
}

static void show_kit_add_picture(uint8_t slot, const char *variant, const char *url) {
    posting_content_event *event = &posting_view_bench_content()->events[0];
    posts_event_images *stored = &posting_view_bench_posts()->events[0];
    posting_pictures_image *image = &event->images[slot];
    event->has_images = 1u;
    if (slot + 1u > event->images_count) event->images_count = show_kit_u8(slot + 1u, POSTING_EVENT_BOOK_IMAGES);
    image->order = show_kit_u16(slot + 1u, POSTING_EVENT_BOOK_IMAGES);
    show_kit_copy_text(image->variant, &image->var_len, POSTING_PICTURES_NAME_BYTES, variant);
    image->url_len = show_kit_u16(strlen(url), POSTING_PICTURES_ADDRESS_MAX);
    memcpy(image->url, url, image->url_len);
    stored->used = 1u;
    posting_view_bench_id(stored->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    stored->count = event->images_count;
    stored->images[slot] = *image;
}

static void show_kit_sync_hash(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    rigor_require(posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash));
}

static void show_kit_approve(uint8_t state) {
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    show_kit_sync_hash();
    rigor_require(posting_content_kit_approve(posting_view_bench_content(), held->post_id));
    held->state = state;
}

static void show_kit_put_post_images(const char *const *names, uint8_t count) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    entry->image_count = count;
    held->image_count = count;
    memset(entry->images, 0, sizeof entry->images);
    memset(held->images, 0, sizeof held->images);
    for (uint8_t idx = 0u; idx < count; idx++) {
        size_t len = strlen(names[idx]);
        size_t offset = (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        memcpy(entry->images + offset, names[idx], len);
        memcpy(held->images + offset, names[idx], len);
    }
}

static void show_kit_fill_held_post(uint8_t state, uint32_t revision, int64_t start_after_s, const char *text) {
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    size_t len = text == NULL ? 0u : strlen(text);
    memset(held, 0, sizeof *held);
    posting_view_bench_id(held->post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    posting_view_bench_id(held->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    held->used = 1u;
    held->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    held->brand = 1u;
    held->state = state;
    held->revision = revision;
    held->event_start_utc = POSTING_VIEW_SHOW_KIT_NOW + start_after_s;
    memcpy(held->lang, "en", 2u);
    held->text_bytes = show_kit_u16(len, POSTING_BOOK_TEXT_MAX);
    if (held->text_bytes > 0u) memcpy(held->text, text, held->text_bytes);
}

static void show_kit_seed_post_both(uint8_t state, uint32_t revision, int64_t start_after_s, const char *text) {
    posting_view_bench_post_spec spec = {.num = POSTING_VIEW_SHOW_KIT_POST,
                                         .channel = POSTING_VIEW_SHOW_KIT_CHAN,
                                         .state = state,
                                         .text = text,
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US,
                                         .event_start_utc = POSTING_VIEW_SHOW_KIT_NOW + start_after_s};
    posts_entry *entry;
    posting_view_bench_seed_post(&spec);
    entry = &posting_view_bench_posts()->entries[0];
    entry->revision = revision;
    memcpy(entry->lang, "en", 2u);
    show_kit_fill_held_post(state, revision, start_after_s, text);
    show_kit_sync_hash();
}

static void show_kit_fill_held_pub(const publications_record *rec, uint8_t state, int64_t due_utc) {
    posting_content_pub *pub = &posting_view_bench_content()->pubs[0];
    memset(pub, 0, sizeof *pub);
    memcpy(pub->pub_id, rec->pub_id, EDITORIAL_ID_BYTES);
    memcpy(pub->post_id, rec->post_id, EDITORIAL_ID_BYTES);
    pub->used = 1u;
    pub->revision = rec->revision;
    pub->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    pub->state = state;
    pub->mode = POSTING_BOOK_MODE_API;
    pub->due_utc = due_utc;
}

static void show_kit_seed_pub_both(uint32_t revision, uint8_t state, int64_t due_utc, const char *url) {
    posting_view_bench_pub_spec spec = {.num = 1u, .channel = POSTING_VIEW_SHOW_KIT_CHAN, .state = state,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US, .url = url};
    publications_record *rec;
    posting_view_bench_seed_pub(&spec);
    rec = &posting_view_bench_pubs()->records[0];
    posting_view_bench_id(rec->post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    rec->revision = revision;
    rec->due_utc = due_utc;
    rec->mode = EDITORIAL_MODE_API;
    rigor_require(publications_key(rec->post_id, rec->revision, rec->channel, rec->pub_id));
    show_kit_fill_held_pub(rec, state, due_utc);
}

static void show_kit_seed_draft_ready(void) {
    static const char *const names[2] = {"poster", "story"};
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Autumn Night", "autumn-night");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Come hear the band.");
    show_kit_add_picture(0u, "poster", "https://cdn.example.test/img/poster.jpg");
    show_kit_add_picture(1u, "story", "https://cdn.example.test/img/story.jpg");
    show_kit_put_post_images(names, 2u);
    show_kit_sync_hash();
}

static void show_kit_seed_draft_needs(void) {
    show_kit_set_channel(EDITORIAL_MODE_API, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 1u, 4u);
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Night One", "night-one");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Doors open at eight.");
}

static void show_kit_seed_draft_two_short(void) {
    show_kit_set_channel(EDITORIAL_MODE_API, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE, 2u, 4u);
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Two Pics", "two-pics");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Need two pictures.");
}

static void show_kit_seed_draft_typed(void) {
    posts_entry *entry;
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY,
                        "Title\nplace: x state: posted do=y\x01\x7f", "typed-slug");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY,
                            "Line one\nplace: x\nstate: posted\n do=y\x01\x7f\xc0\xaf");
    entry = &posting_view_bench_posts()->entries[0];
    entry->origin = EDITORIAL_ORIGIN_PERSON;
    entry->editor = 7u;
}

static void show_kit_seed_approved_planned(void) {
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Planned Show", "planned-show");
    show_kit_seed_post_both(EDITORIAL_POST_SCHEDULED_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Planned body.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_DUE_STATE, POSTING_VIEW_SHOW_KIT_NOW + 3600, NULL);
    show_kit_approve(EDITORIAL_POST_SCHEDULED_STATE);
}

static void show_kit_seed_being_sent(void) {
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Sending Show", "sending-show");
    show_kit_seed_post_both(EDITORIAL_POST_SCHEDULED_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Sending body.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_IN_FLIGHT_STATE, POSTING_VIEW_SHOW_KIT_NOW + 60, NULL);
    posting_view_bench_content()->pubs[0].sent.is_under_way = 1u;
    show_kit_approve(EDITORIAL_POST_SCHEDULED_STATE);
}

static void show_kit_set_remote(const char *number) {
    posting_content_pub *pub = &posting_view_bench_content()->pubs[0];
    pub->remote_id_bytes = show_kit_u8(strlen(number), POSTING_BOOK_REMOTE_ID_MAX);
    memcpy(pub->remote_id, number, pub->remote_id_bytes);
}

static posting_alert_record *show_kit_seed_alert(uint8_t kind) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[0];
    memset(record, 0, sizeof *record);
    record->active = 1u;
    record->kind = kind;
    record->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    record->reason = 1u;
    record->count = 1u;
    record->last_us = POSTING_VIEW_BENCH_BASE_US;
    posting_view_bench_id(record->post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    posting_view_bench_id(record->subject, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    return record;
}

static void show_kit_seed_posted_address(void) {
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Live Show", "live-show");
    show_kit_seed_post_both(EDITORIAL_POST_SCHEDULED_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Live body.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_LIVE_STATE, POSTING_VIEW_SHOW_KIT_NOW - 60, "https://post.example.test/42");
    show_kit_set_remote("42");
    show_kit_approve(EDITORIAL_POST_SCHEDULED_STATE);
}

static void show_kit_seed_failed(void) {
    publications_book *pubs = posting_view_bench_pubs();
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Failed Show", "failed-show");
    show_kit_seed_post_both(EDITORIAL_POST_SCHEDULED_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Failed body.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_FAILED_STATE, POSTING_VIEW_SHOW_KIT_NOW - 60, NULL);
    pubs->records[0].text_bytes = show_kit_u16(strlen("remote refused"), EDITORIAL_ERROR_MAX);
    memcpy(pubs->texts[0], "remote refused", pubs->records[0].text_bytes);
    show_kit_approve(EDITORIAL_POST_SCHEDULED_STATE);
}

static void show_kit_seed_unknown(void) {
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Unknown Show", "unknown-show");
    show_kit_seed_post_both(EDITORIAL_POST_SCHEDULED_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Unknown body.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_UNKNOWN_STATE, POSTING_VIEW_SHOW_KIT_NOW - 60, NULL);
    show_kit_approve(EDITORIAL_POST_SCHEDULED_STATE);
}

static void show_kit_seed_missed(void) {
    posting_alert_record *record = show_kit_seed_alert(POSTING_ALERT_POST_MISSED);
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Missed Show", "missed-show");
    show_kit_seed_post_both(EDITORIAL_POST_SCHEDULED_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Missed body.");
    record->due_utc = POSTING_VIEW_SHOW_KIT_NOW - 3600;
    show_kit_approve(EDITORIAL_POST_SCHEDULED_STATE);
}

static void show_kit_seed_change_live(bool can_edit) {
    uint16_t flags = can_edit ? (EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE) : 0u;
    show_kit_set_channel(EDITORIAL_MODE_API, flags, 0u, 4u);
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Live Edit", "live-edit");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 2u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Updated body.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_LIVE_STATE, POSTING_VIEW_SHOW_KIT_NOW - 60, "https://post.example.test/99");
    show_kit_set_remote("99");
    posting_content_kit_sent_here(posting_view_bench_content());
}

static void show_kit_seed_withdrawn_online(void) {
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Withdrawn Show", "withdrawn-show");
    show_kit_seed_post_both(EDITORIAL_POST_WITHDRAWN_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Gone soon.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_LIVE_STATE, POSTING_VIEW_SHOW_KIT_NOW - 60, "https://post.example.test/7");
    show_kit_set_remote("7");
}

static void show_kit_seed_event_hidden(void) {
    show_kit_seed_event(0u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Hidden Show", "hidden-show");
    show_kit_seed_post_both(EDITORIAL_POST_SCHEDULED_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Still online.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_LIVE_STATE, POSTING_VIEW_SHOW_KIT_NOW - 60, "https://post.example.test/8");
    show_kit_set_remote("8");
    posting_view_bench_content()->events[0].status = POSTING_CONTENT_STATUS_PUBLISHED;
    show_kit_approve(EDITORIAL_POST_SCHEDULED_STATE);
    posting_view_bench_content()->events[0].status = 0u;
}

static void show_kit_seed_event_removed(void) {
    show_kit_seed_post_both(EDITORIAL_POST_WITHDRAWN_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Removed event.");
    posting_view_bench_posts()->entries[0].reason = EDITORIAL_WITHDRAW_EVENT_REMOVED;
}

static void show_kit_seed_rejected(void) {
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Rejected Show", "rejected-show");
    show_kit_seed_post_both(EDITORIAL_POST_REJECTED_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "No thanks.");
}

static void show_kit_seed_no_destination(void) {
    memset(&posting_view_bench_content()->places.channel_route_ids[0], 0, sizeof(posting_route_ids));
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Nowhere Show", "nowhere-show");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "No destination yet.");
}

static void show_kit_seed_channel_stopped(void) {
    posting_alert_record *record = show_kit_seed_alert(POSTING_ALERT_CHANNEL_HALTED);
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Stopped Show", "stopped-show");
    show_kit_seed_post_both(EDITORIAL_POST_SCHEDULED_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Stopped body.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_DUE_STATE, POSTING_VIEW_SHOW_KIT_NOW + 600, NULL);
    record->http_status = 500u;
    show_kit_approve(EDITORIAL_POST_SCHEDULED_STATE);
}

static void show_kit_seed_channel_off(void) {
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Off Show", "off-show");
    show_kit_seed_post_both(EDITORIAL_POST_SCHEDULED_STATE, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Off body.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_DUE_STATE, POSTING_VIEW_SHOW_KIT_NOW + 600, NULL);
    posting_alerts_note_switch(posting_view_bench_alerts(), POSTING_VIEW_SHOW_KIT_CHAN, false);
    show_kit_approve(EDITORIAL_POST_SCHEDULED_STATE);
}

static void show_kit_seed_channel_manual(void) {
    show_kit_set_channel(EDITORIAL_MODE_MANUAL, 0u, 0u, 4u);
    posting_view_bench_content()->channels[0].mode_said = posting_channel_mode_by_descriptor(
        posting_channel_mode_by_setting(0u, POSTING_CHANNEL_MODE_MANUAL), POSTING_CHANNEL_MODE_MANUAL);
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Manual Show", "manual-show");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Manual body.");
}

static void show_kit_seed_no_text(void) {
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Empty Show", "empty-show");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "");
}

void posting_view_show_kit_cyrillic(char out[8193]) {
    static const char pair[2] = "\xd0\xaf";
    for (size_t idx = 0u; idx < 8192u; idx += 2u) {
        out[idx] = pair[0];
        out[idx + 1u] = pair[1];
    }
    out[8192] = '\0';
}

static void show_kit_seed_cyrillic(void) {
    posting_view_show_kit_cyrillic(show_kit_long_text);
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Cyrillic", "cyrillic");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, show_kit_long_text);
}

static void show_kit_seed_four_pictures(void) {
    static const char *const names[4] = {"one", "two", "three", "four"};
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Four Pics", "four-pics");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 1u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Four pictures.");
    show_kit_add_picture(0u, "one", "https://cdn.example.test/img/1.jpg");
    show_kit_add_picture(1u, "two", "https://cdn.example.test/img/2.jpg");
    show_kit_add_picture(2u, "three", "https://cdn.example.test/img/3.jpg");
    show_kit_add_picture(3u, "four", "https://other.example.test/4.jpg");
    show_kit_put_post_images(names, 4u);
    show_kit_sync_hash();
}

static void show_kit_seed_pubs_17(void) {
    publications_book *pubs = posting_view_bench_pubs();
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Many Pubs", "many-pubs");
    show_kit_seed_post_both(EDITORIAL_POST_SCHEDULED_STATE, 17u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Seventeen pubs.");
    memset(show_kit_long_url, 0, sizeof show_kit_long_url);
    memcpy(show_kit_long_url, "https://post.example.test/p", 27u);
    for (uint32_t idx = 0u; idx < 17u; idx++) {
        posting_view_bench_pub_spec spec = {.num = idx + 1u, .channel = POSTING_VIEW_SHOW_KIT_CHAN,
                                            .state = EDITORIAL_PUB_FAILED_STATE,
                                            .stamp_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)idx,
                                            .url = show_kit_long_url};
        posting_view_bench_seed_pub(&spec);
        posting_view_bench_id(pubs->records[idx].post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
        pubs->records[idx].revision = idx + 1u;
    }
    show_kit_approve(EDITORIAL_POST_SCHEDULED_STATE);
}

static void show_kit_seed_taken_down_twice(void) {
    pub_follow_state *follow = posting_view_bench_follow();
    show_kit_seed_event(POSTING_CONTENT_STATUS_PUBLISHED, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Again Show", "again-show");
    show_kit_seed_post_both(EDITORIAL_POST_DRAFT, 2u, 10 * POSTING_VIEW_SHOW_KIT_DAY, "Wanted again body.");
    show_kit_seed_pub_both(1u, EDITORIAL_PUB_LIVE_STATE, POSTING_VIEW_SHOW_KIT_NOW - 60, "https://post.example.test/55");
    show_kit_set_remote("55");
    follow->actions[0] = (pub_follow_action){.channel = POSTING_VIEW_SHOW_KIT_CHAN,
                                             .operation = EDITORIAL_FOLLOW_OP_DELETE,
                                             .status = PUB_FOLLOW_STATUS_PENDING};
    memcpy(follow->actions[0].pub_id, posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    follow->action_count = 1u;
}

static void show_kit_seed_tail(posting_view_show_kit_case which) {
    if (which == SHOW_KIT_NO_TEXT) show_kit_seed_no_text();
    else if (which == SHOW_KIT_CYRILLIC_8192) show_kit_seed_cyrillic();
    else if (which == SHOW_KIT_FOUR_PICTURES_ONE_BAD) show_kit_seed_four_pictures();
    else if (which == SHOW_KIT_PUBS_17) show_kit_seed_pubs_17();
    else if (which == SHOW_KIT_TAKEN_DOWN_TWICE) show_kit_seed_taken_down_twice();
}

static void show_kit_seed_more(posting_view_show_kit_case which) {
    if (which == SHOW_KIT_EVENT_REMOVED) show_kit_seed_event_removed();
    else if (which == SHOW_KIT_REJECTED) show_kit_seed_rejected();
    else if (which == SHOW_KIT_NO_DESTINATION) show_kit_seed_no_destination();
    else if (which == SHOW_KIT_CHANNEL_STOPPED) show_kit_seed_channel_stopped();
    else if (which == SHOW_KIT_CHANNEL_OFF) show_kit_seed_channel_off();
    else if (which == SHOW_KIT_CHANNEL_MANUAL) show_kit_seed_channel_manual();
    else show_kit_seed_tail(which);
}

static void show_kit_seed_mid(posting_view_show_kit_case which) {
    if (which == SHOW_KIT_UNKNOWN) show_kit_seed_unknown();
    else if (which == SHOW_KIT_MISSED) show_kit_seed_missed();
    else if (which == SHOW_KIT_CHANGE_CAN_EDIT) show_kit_seed_change_live(true);
    else if (which == SHOW_KIT_CHANGE_NO_EDIT) show_kit_seed_change_live(false);
    else if (which == SHOW_KIT_WITHDRAWN_ONLINE) show_kit_seed_withdrawn_online();
    else if (which == SHOW_KIT_EVENT_HIDDEN) show_kit_seed_event_hidden();
    else show_kit_seed_more(which);
}

void posting_view_show_kit_seed(posting_view_show_kit_case which) {
    if (which == SHOW_KIT_DRAFT_READY) show_kit_seed_draft_ready();
    else if (which == SHOW_KIT_DRAFT_NEEDS) show_kit_seed_draft_needs();
    else if (which == SHOW_KIT_DRAFT_TWO_SHORT) show_kit_seed_draft_two_short();
    else if (which == SHOW_KIT_DRAFT_TYPED) show_kit_seed_draft_typed();
    else if (which == SHOW_KIT_APPROVED_PLANNED) show_kit_seed_approved_planned();
    else if (which == SHOW_KIT_BEING_SENT) show_kit_seed_being_sent();
    else if (which == SHOW_KIT_POSTED_ADDRESS) show_kit_seed_posted_address();
    else if (which == SHOW_KIT_FAILED) show_kit_seed_failed();
    else show_kit_seed_mid(which);
}

bool posting_view_show_kit_render(posting_view_bench *bench, posting_view_show_kit_case which) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1u, .person = 1u, .caller = 1u}, .address = {.system = 1u, .slot = 1u}},
                                      .action = POSTING_TOOL_SHOW, .outcome = 1u, .has_blob = 1u};
    posting_view_bench_id(ans.post_id, 0x10u, which == SHOW_KIT_UNKNOWN_ID ? 99u : POSTING_VIEW_SHOW_KIT_POST);
    return posting_view_bench_render(bench, &ans, NULL, 0u) == EVTEST_OK;
}
