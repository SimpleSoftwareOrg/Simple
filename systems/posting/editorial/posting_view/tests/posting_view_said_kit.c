#include "systems/posting/editorial/posting_view/tests/posting_view_said_kit.h"

#include <string.h>

#include "rt/require.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

typedef void (*view_said_change_fn)(void);

static char view_said_kit_url[64];

static void view_said_kit_sync_hash(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    rigor_require(posting_view_bench_posts()->count == 0u ||
                  posts_post_content_hash(posting_view_bench_posts(), entry->post_id, entry->content_hash));
}

static uint8_t view_said_kit_u8(size_t value, size_t limit) {
    uint8_t out = 0u;
    size_t bounded = value <= limit ? value : limit;
    if (bounded <= UINT8_MAX) {
        memcpy(&out, &bounded, sizeof out);
    }
    return out;
}

static uint16_t view_said_kit_u16(size_t value, size_t limit) {
    uint16_t out = 0u;
    size_t bounded = value <= limit ? value : limit;
    if (bounded <= UINT16_MAX) {
        memcpy(&out, &bounded, sizeof out);
    }
    return out;
}

static void view_said_kit_set_text(const char *text, size_t len) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    uint16_t safe_len = view_said_kit_u16(len, 8192u);
    entry->text_bytes = safe_len;
    held->text_bytes = safe_len;
    if (safe_len > 0u) {
        memcpy(posting_view_bench_posts()->texts[0], text, safe_len);
        memcpy(held->text, text, safe_len);
    }
    view_said_kit_sync_hash();
}

static void view_said_kit_fill_pub_flags(posting_content_pub *held, uint8_t state) {
    if (state == EDITORIAL_PUB_LIVE_STATE) {
        held->remote_id_bytes = 2u;
        memcpy(held->remote_id, "42", 2u);
    }
    if (state == EDITORIAL_PUB_IN_FLIGHT_STATE) {
        held->sent.is_under_way = 1u;
        held->sent.has_left = 1u;
    }
}

static void view_said_kit_fill_held_pub(const publications_record *rec, uint8_t state) {
    size_t slot = (size_t)(rec - posting_view_bench_pubs()->records);
    posting_content_pub *held = &posting_view_bench_content()->pubs[slot];
    memset(held, 0, sizeof *held);
    memcpy(held->pub_id, rec->pub_id, EDITORIAL_ID_BYTES);
    memcpy(held->post_id, rec->post_id, EDITORIAL_ID_BYTES);
    held->used = 1u;
    held->revision = rec->revision;
    held->channel = rec->channel;
    held->state = state;
    held->mode = POSTING_BOOK_MODE_API;
    held->due_utc = rec->due_utc;
    view_said_kit_fill_pub_flags(held, state);
}

static void view_said_kit_put_pub_url(publications_book *pubs, uint32_t slot, const char *url) {
    publications_record *rec = &pubs->records[slot];
    size_t url_len = url == NULL ? 0u : strlen(url);
    if (url_len > 0u) {
        rec->url_bytes = view_said_kit_u16(url_len, sizeof pubs->urls[slot]);
        memcpy(pubs->urls[slot], url, rec->url_bytes);
    }
    if (pubs->count <= slot) pubs->count = slot + 1u;
}

static void view_said_kit_put_pub(uint32_t slot, uint32_t rev, uint8_t state, const char *url) {
    publications_book *pubs = posting_view_bench_pubs();
    publications_record *rec = &pubs->records[slot];
    memset(rec, 0, sizeof *rec);
    posting_view_bench_id(rec->post_id, 0x10u, POSTING_VIEW_SHOW_KIT_POST);
    rec->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    rec->revision = rev;
    rec->state = state;
    rec->mode = EDITORIAL_MODE_API;
    rec->due_utc = POSTING_VIEW_SHOW_KIT_NOW + 600;
    rec->changed_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)slot;
    rigor_require(publications_key(rec->post_id, rev, rec->channel, rec->pub_id));
    view_said_kit_put_pub_url(pubs, slot, url);
    view_said_kit_fill_held_pub(rec, state);
}

static void view_said_kit_put_pic_names(uint8_t slot, const char *name, uint8_t name_len, uint8_t count) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    size_t offset = (size_t)slot * EDITORIAL_IMAGE_NAME_BYTES;
    entry->image_count = count;
    held->image_count = count;
    memset(entry->images + offset, 0, EDITORIAL_IMAGE_NAME_BYTES);
    memset(held->images + offset, 0, EDITORIAL_IMAGE_NAME_BYTES);
    memcpy(entry->images + offset, name, name_len);
    memcpy(held->images + offset, name, name_len);
}

static void view_said_kit_store_pic(uint8_t slot, const posting_pictures_image *img, uint8_t count) {
    posts_event_images *stored = &posting_view_bench_posts()->events[0];
    stored->used = 1u;
    posting_view_bench_id(stored->event_id, 0x20u, POSTING_VIEW_SHOW_KIT_EVENT);
    stored->count = count;
    stored->images[slot] = *img;
}

static void view_said_kit_add_pic(uint8_t slot, const char *name, const char *url) {
    posting_content_event *event = &posting_view_bench_content()->events[0];
    posting_pictures_image *img = &event->images[slot];
    uint8_t name_len = view_said_kit_u8(strlen(name), sizeof img->variant);
    uint16_t url_len = view_said_kit_u16(strlen(url), sizeof img->url);
    uint8_t next_count = view_said_kit_u8((size_t)slot + 1u, POSTING_EVENT_BOOK_IMAGES);
    event->has_images = 1u;
    if (next_count > event->images_count) {
        event->images_count = next_count;
    }
    img->order = next_count;
    memset(img->variant, 0, sizeof img->variant);
    img->var_len = name_len;
    memcpy(img->variant, name, name_len);
    memset(img->url, 0, sizeof img->url);
    img->url_len = url_len;
    memcpy(img->url, url, url_len);
    view_said_kit_store_pic(slot, img, event->images_count);
    view_said_kit_put_pic_names(slot, name, name_len, event->images_count);
}

static void view_said_kit_hidden_sign(void) { view_said_kit_set_text("hello\xe2\x80\x8bworld", 13u); }
static void view_said_kit_tab(void) { view_said_kit_set_text("hello\tworld", 11u); }

static void view_said_kit_no_text_bare(void) {
    posting_content_channel *chan = &posting_view_bench_content()->channels[0];
    posting_route_form *form = &posting_view_bench_content()->places.forms[0];
    chan->desc.service = POSTING_CONTENT_SERVICE_WITH_EVENT;
    chan->has_desc = 1u;
    form->enabled = 1u;
    form->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    form->route_id = 1u;
    form->parts = 0u;
    view_said_kit_set_text("", 0u);
}

static void view_said_kit_four_pictures(void) {
    view_said_kit_add_pic(0u, "one", "https://cdn.example.test/img/1.jpg");
    view_said_kit_add_pic(1u, "two", "https://cdn.example.test/img/2.jpg");
    view_said_kit_add_pic(2u, "three", "https://cdn.example.test/img/3.jpg");
    view_said_kit_add_pic(3u, "four", "https://cdn.example.test/img/4.jpg");
    view_said_kit_sync_hash();
}

static void view_said_kit_pic_no_addr(void) {
    view_said_kit_add_pic(0u, "bare", "");
    view_said_kit_sync_hash();
}

static void view_said_kit_pic_unknown(void) {
    posting_content_channel *chan = &posting_view_bench_content()->channels[0];
    chan->desc.service = 1u;
    chan->desc.media_formats = EDITORIAL_MEDIA_JPEG;
    view_said_kit_add_pic(0u, "odd", "https://cdn.example.test/img/pic_no_ext");
    view_said_kit_sync_hash();
}

static void view_said_kit_pic_stays(void) {
    posting_content_channel *chan = &posting_view_bench_content()->channels[0];
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    chan->desc.flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;
    entry->revision = 2u;
    held->revision = 2u;
    entry->state = EDITORIAL_POST_DRAFT;
    held->state = EDITORIAL_POST_DRAFT;
    view_said_kit_put_pub(0u, 1u, EDITORIAL_PUB_LIVE_STATE, "https://post.example.test/live1");
    view_said_kit_add_pic(0u, "newpic", "https://cdn.example.test/img/new.jpg");
    view_said_kit_sync_hash();
}

static void view_said_kit_chan_disabled(void) {
    posting_view_bench_content()->channels[0].enabled = 0u;
    posting_view_bench_content()->channels[0].desc.enabled = 0u;
}

static void view_said_kit_switched_off(void) {
    posting_alerts_note_switch(posting_view_bench_alerts(), POSTING_VIEW_SHOW_KIT_CHAN, false);
}

static void view_said_kit_stopped(void) {
    posting_alert_record *rec = &posting_view_bench_alerts()->records[0];
    memset(rec, 0, sizeof *rec);
    rec->active = 1u;
    rec->kind = POSTING_ALERT_CHANNEL_HALTED;
    rec->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    rec->http_status = 500u;
    rec->subject[0] = POSTING_VIEW_SHOW_KIT_CHAN;
}

static void view_said_kit_by_hand(void) {
    posting_content_channel *chan = &posting_view_bench_content()->channels[0];
    chan->mode = EDITORIAL_MODE_MANUAL;
    chan->desc.mode = EDITORIAL_MODE_MANUAL;
    chan->desc.flags = 0u;
    chan->mode_said = posting_channel_mode_by_descriptor(
        posting_channel_mode_by_setting(0u, POSTING_CHANNEL_MODE_MANUAL), POSTING_CHANNEL_MODE_MANUAL);
}

static void view_said_kit_test_account(void) {
    posting_view_bench_content()->places.channel_account[0] = POSTING_ROUTE_ACCOUNT_TEST;
}

static void view_said_kit_event_hidden(void) {
    posting_view_bench_content()->events[0].status = 0u;
}

static void view_said_kit_event_removed(void) {
    posting_view_bench_content()->events[0].used = 0u;
}

static void view_said_kit_event_cancelled(void) {
    posting_view_bench_content()->events[0].status = POSTING_CONTENT_STATUS_CANCELLED;
}

static void view_said_kit_event_begun(void) {
    posting_content_event *event = &posting_view_bench_content()->events[0];
    event->start_utc = POSTING_VIEW_SHOW_KIT_NOW - 600;
    event->end_utc = POSTING_VIEW_SHOW_KIT_NOW + 3600;
}

static void view_said_kit_week_core(week_watch_state *week, const uint8_t *event_id,
                                    const week_watch_event *core, uint64_t source) {
    posting_event_fact fact = {.event_id = event_id, .source_seq = source, .time_us = 0,
                               .end_utc = core->end_utc, .kind = POSTING_EVENT_CORE};
    week_watch_event_core(week, &fact, core);
}

static void view_said_kit_week_name(week_watch_state *week, const uint8_t *event_id, const char *name, uint32_t len) {
    posting_event_fact fact = {.event_id = event_id, .source_seq = 2u, .time_us = 0, .kind = POSTING_EVENT_NAME};
    week_watch_event_name(week, &fact, name, len);
}

static void view_said_kit_week_cancelled(void) {
    week_watch_state *week = &posting_view_bench_alerts()->week;
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    uint8_t named_event[EDITORIAL_ID_BYTES];
    week_watch_event core = {.start_utc = POSTING_VIEW_SHOW_KIT_NOW + 86400,
                             .end_utc = POSTING_VIEW_SHOW_KIT_NOW + 90000,
                             .brand = 1u, .status = DRAFTING_STATUS_PUBLISHED, .has_core = 1u};
    week_watch_written written = {.post_id = entry->post_id, .text_hash = entry->content_hash,
                                  .start_utc = core.start_utc, .revision = entry->revision,
                                  .brand = 1u, .channel = entry->channel};
    posting_view_bench_id(named_event, 0x22u, 7u);
    memcpy(core.event_id, named_event, EDITORIAL_ID_BYTES);
    view_said_kit_week_core(week, named_event, &core, 1u);
    view_said_kit_week_name(week, named_event, "Cancelled Night", 15u);
    week_watch_text(week, &written);
    week_watch_online(week, entry->post_id, entry->post_id);
    core.status = DRAFTING_STATUS_CANCELLED;
    view_said_kit_week_core(week, named_event, &core, 3u);
}

static void view_said_kit_follow_withdrawn(void) {
    pub_follow_state *follow = posting_view_bench_follow();
    publications_record *rec = &posting_view_bench_pubs()->records[0];
    if (rec->state == 0u) view_said_kit_put_pub(0u, 1u, EDITORIAL_PUB_LIVE_STATE, "https://post.example.test/fw");
    follow->marks[0] = (pub_follow_mark){.channel = rec->channel, .state = PUB_FOLLOW_MARK_WITHDRAWN,
                                         .changed_us = POSTING_VIEW_BENCH_BASE_US, .used = 1u};
    memcpy(follow->marks[0].pub_id, rec->pub_id, EDITORIAL_ID_BYTES);
}

static void view_said_kit_taking_down(void) {
    pub_follow_state *follow = posting_view_bench_follow();
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    entry->revision = 2u;
    held->revision = 2u;
    entry->state = EDITORIAL_POST_DRAFT;
    held->state = EDITORIAL_POST_DRAFT;
    view_said_kit_put_pub(0u, 1u, EDITORIAL_PUB_LIVE_STATE, "https://post.example.test/td");
    follow->actions[0] = (pub_follow_action){.channel = POSTING_VIEW_SHOW_KIT_CHAN,
                                             .operation = EDITORIAL_FOLLOW_OP_DELETE,
                                             .status = PUB_FOLLOW_STATUS_PENDING};
    memcpy(follow->actions[0].pub_id, posting_view_bench_pubs()->records[0].pub_id, EDITORIAL_ID_BYTES);
    follow->action_count = 1u;
    view_said_kit_sync_hash();
}

static void view_said_kit_gone_checks(uint8_t checks) {
    publications_record *rec = &posting_view_bench_pubs()->records[0];
    channels_gone event = {.channel = POSTING_VIEW_SHOW_KIT_CHAN,
                           .gone_utc = POSTING_VIEW_SHOW_KIT_NOW - 60, .absent_count = checks};
    ev_head head = {.kind = CHANNELS_GONE, .len = sizeof event, .time_us = POSTING_VIEW_BENCH_BASE_US};
    if (rec->state == 0u) view_said_kit_put_pub(0u, 1u, EDITORIAL_PUB_LIVE_STATE, "https://post.example.test/gn");
    memcpy(event.pub_id, rec->pub_id, EDITORIAL_ID_BYTES);
    rigor_require(pub_marks_fold(posting_view_bench_marks(), &head, &event));
}

static void view_said_kit_gone_one(void) { view_said_kit_gone_checks(1u); }
static void view_said_kit_gone_three(void) { view_said_kit_gone_checks(3u); }

static void view_said_kit_pub_state(uint8_t state, uint8_t reason) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    view_said_kit_put_pub(0u, entry->revision, state, "https://post.example.test/ps");
    posting_view_bench_pubs()->records[0].reason = reason;
}

static void view_said_kit_pub_unknown(void) { view_said_kit_pub_state(EDITORIAL_PUB_UNKNOWN_STATE, 0u); }
static void view_said_kit_pub_failed(void) { view_said_kit_pub_state(EDITORIAL_PUB_FAILED_STATE, 0u); }
static void view_said_kit_pub_in_flight(void) { view_said_kit_pub_state(EDITORIAL_PUB_IN_FLIGHT_STATE, 0u); }

static void view_said_kit_pub_waits_person(void) {
    view_said_kit_pub_state(EDITORIAL_PUB_WAITS_PERSON_STATE, EDITORIAL_WAIT_UNKNOWN);
}

static void view_said_kit_older_rev(uint8_t old_state, bool new_live) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    entry->revision = 2u;
    held->revision = 2u;
    view_said_kit_put_pub(0u, 1u, old_state, "https://post.example.test/old");
    if (new_live) view_said_kit_put_pub(1u, 2u, EDITORIAL_PUB_LIVE_STATE, "https://post.example.test/new");
    view_said_kit_sync_hash();
}

static void view_said_kit_older_live(void) { view_said_kit_older_rev(EDITORIAL_PUB_LIVE_STATE, false); }
static void view_said_kit_older_unknown(void) { view_said_kit_older_rev(EDITORIAL_PUB_UNKNOWN_STATE, true); }

static void view_said_kit_pubs_17(void) {
    memset(view_said_kit_url, 0, sizeof view_said_kit_url);
    memcpy(view_said_kit_url, "https://post.example.test/p", 27u);
    for (uint32_t idx = 0u; idx < 17u; idx++) {
        view_said_kit_put_pub(idx, idx + 1u, EDITORIAL_PUB_FAILED_STATE, view_said_kit_url);
    }
}

static void view_said_kit_kept_text(bool with_new_time) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    drafting_event *event = &posting_view_bench_drafting()->events[0];
    if (with_new_time) {
        entry->event_start_utc = 1800007200;
        held->event_start_utc = 1800007200;
        event->core.start_utc = 1800003600;
        view_said_kit_set_text("Dance with us at 10:00, 15.01!", 30u);
    } else {
        event->core.start_utc = 1800093600;
        view_said_kit_set_text("Words of a person", 17u);
    }
}

static void view_said_kit_kept(bool with_new_time) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    drafting_event *event = &posting_view_bench_drafting()->events[0];
    entry->state = EDITORIAL_POST_STALE_STATE;
    held->state = EDITORIAL_POST_STALE_STATE;
    entry->origin = EDITORIAL_ORIGIN_PERSON;
    entry->reason = with_new_time ? EDITORIAL_STALE_EVENT_CHANGED : EDITORIAL_STALE_RULE_CHANGED;
    event->used = 1u;
    event->has_core = 1u;
    event->core.status = DRAFTING_STATUS_PUBLISHED;
    memcpy(event->event_id, entry->event_id, EDITORIAL_ID_BYTES);
    memcpy(event->name, "Harbour Night", 13u);
    event->name_len = 13u;
    view_said_kit_kept_text(with_new_time);
}

static void view_said_kit_kept_new_text(void) { view_said_kit_kept(false); }
static void view_said_kit_kept_new_time(void) { view_said_kit_kept(true); }

static void view_said_kit_refusal(void) {
    posting_alert_record *rec = &posting_view_bench_alerts()->records[1];
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    memset(rec, 0, sizeof *rec);
    rec->active = 1u;
    rec->kind = POSTING_ALERT_PUB_ATTENTION;
    rec->reason = POSTING_ALERT_REASON_DELETE_REFUSED;
    rec->channel = POSTING_VIEW_SHOW_KIT_CHAN;
    memcpy(rec->post_id, entry->post_id, EDITORIAL_ID_BYTES);
    posting_view_bench_id(rec->subject, 0x30u, 1u);
}

static void view_said_kit_lost_plan(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    editorial_post_scheduled plan = {.revision = entry->revision, .channel = entry->channel,
                                     .due_utc = POSTING_VIEW_SHOW_KIT_NOW + 86400};
    editorial_post_stale stale = {.revision = entry->revision, .reason = EDITORIAL_STALE_RULE_CHANGED};
    ev_head head = {.kind = EDITORIAL_POST_SCHEDULED, .len = sizeof plan, .time_us = POSTING_VIEW_BENCH_BASE_US};
    memcpy(plan.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(stale.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    rigor_require(posting_alerts_fold(posting_view_bench_alerts(), &head, &plan));
    head.kind = EDITORIAL_POST_STALE;
    head.len = sizeof stale;
    rigor_require(posting_alerts_fold(posting_view_bench_alerts(), &head, &stale));
}

static void view_said_kit_missed_post(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_alert_record *rec = &posting_view_bench_alerts()->records[2];
    memset(rec, 0, sizeof *rec);
    rec->active = 1u;
    rec->kind = POSTING_ALERT_POST_MISSED;
    rec->channel = entry->channel;
    rec->due_utc = POSTING_VIEW_SHOW_KIT_NOW - 3600;
    memcpy(rec->subject, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(rec->post_id, entry->post_id, EDITORIAL_ID_BYTES);
}

static void view_said_kit_wanted_again(void) {
    pub_follow_state *follow = posting_view_bench_follow();
    publications_record *rec = &posting_view_bench_pubs()->records[0];
    view_said_kit_taking_down();
    follow->actions[0].wanted_again = 1u;
    follow->actions[0].changed_us = POSTING_VIEW_BENCH_BASE_US + 100;
    follow->actions[0].withdrawn_for = EDITORIAL_FOLLOW_ALERT_PERSON;
    memcpy(follow->actions[0].pub_id, rec->pub_id, EDITORIAL_ID_BYTES);
}

static void view_said_kit_cut_fields(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    drafting_event *event = &posting_view_bench_drafting()->events[0];
    event->used = 1u;
    event->has_core = 1u;
    event->has_content = 1u;
    memcpy(event->event_id, entry->event_id, EDITORIAL_ID_BYTES);
    event->cut_fields = 5u;
    entry->has_used_fields = 1u;
    entry->used_fields = event->cut_fields;
}

void view_said_kit_mark_no_event(void) {
    posts_entry *entry = &posting_view_bench_posts()->entries[0];
    posting_content_post *held = &posting_view_bench_content()->posts[0];
    posting_approval_mark_no_event(entry->event_id);
    posting_approval_mark_no_event(held->event_id);
    entry->event_start_utc = 0;
    held->event_start_utc = 0;
    posting_view_bench_content()->events[0].used = 0u;
    view_said_kit_sync_hash();
}

static const view_said_change_fn view_said_kit_table[VIEW_SAID_CHANGE_COUNT] = {
    [VIEW_SAID_CHANGE_HIDDEN_SIGN] = view_said_kit_hidden_sign,
    [VIEW_SAID_CHANGE_TAB] = view_said_kit_tab,
    [VIEW_SAID_CHANGE_NO_TEXT_BARE] = view_said_kit_no_text_bare,
    [VIEW_SAID_CHANGE_FOUR_PICTURES] = view_said_kit_four_pictures,
    [VIEW_SAID_CHANGE_PIC_NO_ADDR] = view_said_kit_pic_no_addr,
    [VIEW_SAID_CHANGE_PIC_UNKNOWN] = view_said_kit_pic_unknown,
    [VIEW_SAID_CHANGE_PIC_STAYS] = view_said_kit_pic_stays,
    [VIEW_SAID_CHANGE_CHAN_DISABLED] = view_said_kit_chan_disabled,
    [VIEW_SAID_CHANGE_SWITCHED_OFF] = view_said_kit_switched_off,
    [VIEW_SAID_CHANGE_STOPPED] = view_said_kit_stopped,
    [VIEW_SAID_CHANGE_BY_HAND] = view_said_kit_by_hand,
    [VIEW_SAID_CHANGE_TEST_ACCOUNT] = view_said_kit_test_account,
    [VIEW_SAID_CHANGE_EVENT_HIDDEN] = view_said_kit_event_hidden,
    [VIEW_SAID_CHANGE_EVENT_REMOVED] = view_said_kit_event_removed,
    [VIEW_SAID_CHANGE_EVENT_CANCELLED] = view_said_kit_event_cancelled,
    [VIEW_SAID_CHANGE_EVENT_BEGUN] = view_said_kit_event_begun,
    [VIEW_SAID_CHANGE_WEEK_CANCELLED] = view_said_kit_week_cancelled,
    [VIEW_SAID_CHANGE_FOLLOW_WITHDRAWN] = view_said_kit_follow_withdrawn,
    [VIEW_SAID_CHANGE_TAKING_DOWN] = view_said_kit_taking_down,
    [VIEW_SAID_CHANGE_GONE_ONE] = view_said_kit_gone_one,
    [VIEW_SAID_CHANGE_GONE_THREE] = view_said_kit_gone_three,
    [VIEW_SAID_CHANGE_PUB_UNKNOWN] = view_said_kit_pub_unknown,
    [VIEW_SAID_CHANGE_PUB_FAILED] = view_said_kit_pub_failed,
    [VIEW_SAID_CHANGE_PUB_IN_FLIGHT] = view_said_kit_pub_in_flight,
    [VIEW_SAID_CHANGE_PUB_WAITS_PERSON] = view_said_kit_pub_waits_person,
    [VIEW_SAID_CHANGE_OLDER_LIVE] = view_said_kit_older_live,
    [VIEW_SAID_CHANGE_OLDER_UNKNOWN] = view_said_kit_older_unknown,
    [VIEW_SAID_CHANGE_PUBS_17] = view_said_kit_pubs_17,
    [VIEW_SAID_CHANGE_KEPT_NEW_TEXT] = view_said_kit_kept_new_text,
    [VIEW_SAID_CHANGE_KEPT_NEW_TIME] = view_said_kit_kept_new_time,
    [VIEW_SAID_CHANGE_REFUSAL] = view_said_kit_refusal,
    [VIEW_SAID_CHANGE_LOST_PLAN] = view_said_kit_lost_plan,
    [VIEW_SAID_CHANGE_MISSED_POST] = view_said_kit_missed_post,
    [VIEW_SAID_CHANGE_WANTED_AGAIN] = view_said_kit_wanted_again,
    [VIEW_SAID_CHANGE_CUT_FIELDS] = view_said_kit_cut_fields,
};

void view_said_kit_apply(uint32_t which) {
    if (which < VIEW_SAID_CHANGE_COUNT) {
        view_said_kit_table[which]();
    }
}
