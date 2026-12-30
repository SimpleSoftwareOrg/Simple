#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

#include <string.h>

#include "rt/require.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

static schedule_state posting_view_wait_kit_schedule;
static posting_view_order posting_view_wait_kit_order;

static bool posting_view_wait_kit_zone(void) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    return rules_apply_zone(posting_view_bench_rules(), &zone) == RULES_OK;
}

bool posting_view_wait_kit_open(posting_view_bench *bench) {
    return posting_view_bench_open(bench) && posting_view_wait_kit_zone();
}

void posting_view_wait_kit_again(posting_view_bench *bench) {
    posting_view_bench_reset_facts(bench);
    rigor_require(posting_view_wait_kit_zone());
}

bool posting_view_wait_kit_render(posting_view_bench *bench, uint32_t offset, uint16_t limit) {
    editorial_posting_answered answer = {.call = {.ticket = {.conn = 1u, .person = 1u, .caller = 1u},
                                                  .address = {.system = 1u, .slot = 1u}},
                                         .action = POSTING_TOOL_WAITING,
                                         .outcome = 1u,
                                         .revision = offset,
                                         .count = limit};
    return posting_view_bench_render(bench, &answer, NULL, 0u) == EVTEST_OK;
}

static uint8_t posting_view_wait_kit_u8(size_t value, size_t limit) {
    uint8_t out = 0u;
    size_t bounded = value <= limit ? value : limit;
    if (bounded <= UINT8_MAX) memcpy(&out, &bounded, sizeof out);
    return out;
}

static uint16_t posting_view_wait_kit_u16(size_t value, size_t limit) {
    uint16_t out = 0u;
    size_t bounded = value <= limit ? value : limit;
    if (bounded <= UINT16_MAX) memcpy(&out, &bounded, sizeof out);
    return out;
}

void posting_view_wait_kit_event(uint32_t num, int64_t start_after_s, const char *title) {
    posting_content_event *event = &posting_view_bench_content()->events[num % POSTING_CONTENT_EVENTS_CAP];
    size_t len = title == NULL ? 0u : strlen(title);
    uint8_t safe_len = posting_view_wait_kit_u8(len, CALENDAR_TEXT_MAX);
    memset(event, 0, sizeof *event);
    posting_view_bench_id(event->event_id, 0x20u, num);
    event->used = 1u;
    event->has_core = 1u;
    event->status = POSTING_CONTENT_STATUS_PUBLISHED;
    event->start_utc = POSTING_VIEW_WAIT_KIT_NOW + start_after_s;
    event->end_utc = event->start_utc + 3600;
    if (safe_len == 0u) return;
    event->has_name = 1u;
    event->name_len = safe_len;
    memcpy(event->name, title, safe_len);
}

void posting_view_wait_kit_channel(uint8_t channel, const char *name, uint8_t service, uint8_t image_min) {
    posting_content_channel *meta = &posting_view_bench_content()->channels[channel - 1u];
    drafting_channel *named = &posting_view_bench_drafting()->channels[channel - 1u];
    size_t len = name == NULL ? 0u : strlen(name);
    uint8_t safe_len = posting_view_wait_kit_u8(len, EDITORIAL_CHANNEL_NAME_MAX);
    meta->has_desc = 1u;
    meta->desc = (editorial_channel_desc){.channel = channel, .mode = EDITORIAL_MODE_API, .service = service, .enabled = 1u, .image_min = image_min};
    posting_view_bench_pubs()->channels[channel - 1u].channel = channel;
    posting_view_bench_pubs()->channels[channel - 1u].enabled = 1u;
    named->used = safe_len > 0u ? 1u : 0u;
    named->channel = channel;
    named->name_bytes = safe_len;
    if (safe_len > 0u) memcpy(named->name, name, safe_len);
}

void posting_view_wait_kit_post(uint32_t num, uint8_t channel, uint8_t state, int64_t start_after_s) {
    posting_view_bench_post_spec spec = {.num = num,
                                         .channel = channel,
                                         .state = state,
                                         .text = "Post body",
                                         .stamp_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)num * 1000000,
                                         .event_start_utc = POSTING_VIEW_WAIT_KIT_NOW + start_after_s};
    posting_view_bench_seed_post(&spec);
}

void posting_view_wait_kit_pub(uint32_t num, uint8_t channel, uint8_t state, uint8_t reason) {
    posting_view_bench_pub_spec spec = {.num = num,
                                        .channel = channel,
                                        .state = state,
                                        .reason = reason,
                                        .stamp_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)num * 1000000};
    posting_view_bench_seed_pub(&spec);
    posting_view_bench_pubs()->records[posting_view_bench_pubs()->count - 1u].mode = EDITORIAL_MODE_API;
}

void posting_view_wait_kit_pub_text(uint32_t slot, const char *text) {
    publications_book *pubs = posting_view_bench_pubs();
    size_t len = text == NULL ? 0u : strlen(text);
    uint16_t safe_len = posting_view_wait_kit_u16(len, EDITORIAL_ERROR_MAX);
    pubs->records[slot].text_bytes = safe_len;
    if (safe_len > 0u) memcpy(pubs->texts[slot], text, safe_len);
}

void posting_view_wait_kit_alert(uint32_t num, uint8_t kind, uint8_t channel, uint8_t reason) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[num % POSTING_ALERTS_CAP];
    memset(record, 0, sizeof *record);
    record->active = 1u;
    record->kind = kind;
    record->channel = channel;
    record->reason = reason;
    record->count = 1u;
    record->last_us = POSTING_VIEW_BENCH_BASE_US;
    posting_view_bench_id(record->subject, 0x10u, num);
    posting_view_bench_id(record->post_id, 0x10u, num);
}

void posting_view_wait_kit_seed_missed_limit(uint32_t limit_s) {
    posting_view_bench_alerts()->missed_limit_s = limit_s;
}

static void posting_view_wait_kit_seed_kept(uint32_t num) {
    posts_entry *entry = &posting_view_bench_posts()->entries[posting_view_bench_posts()->count - 1u];
    drafting_event *event = &posting_view_bench_drafting()->events[0];
    entry->origin = EDITORIAL_ORIGIN_PERSON;
    entry->reason = EDITORIAL_STALE_RULE_CHANGED;
    posting_view_bench_seed_cut(entry->event_id, 0u);
    event->has_core = 1u;
    event->core.status = DRAFTING_STATUS_PUBLISHED;
    event->core.start_utc = POSTING_VIEW_WAIT_KIT_NOW + POSTING_VIEW_WAIT_KIT_DAY;
    memcpy(event->name, "Kept Show", 9u);
    event->name_len = 9u;
    (void)num;
}

void posting_view_wait_kit_text_row(uint32_t num, uint8_t group) {
    int64_t ahead = POSTING_VIEW_WAIT_KIT_DAY;
    if (group == POSTING_VIEW_GROUP_PICTURES) {
        posting_view_wait_kit_channel(1u, "news", 1u, 1u);
        posting_view_wait_kit_event(num, ahead, "Pic Show");
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_DRAFT, ahead);
    } else if (group == POSTING_VIEW_GROUP_DRAFTS) {
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_DRAFT, ahead);
    } else if (group == POSTING_VIEW_GROUP_STALE) {
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_STALE_STATE, ahead);
    } else if (group == POSTING_VIEW_GROUP_KEPT) {
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_STALE_STATE, ahead);
        posting_view_wait_kit_seed_kept(num);
    } else if (group == POSTING_VIEW_GROUP_BEGUN) {
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_APPROVED_STATE, -60);
        posting_view_bench_posts()->entries[posting_view_bench_posts()->count - 1u].wanted_revision = 1u;
    }
}

void posting_view_wait_kit_state_row(uint32_t num, uint8_t group) {
    int64_t ahead = POSTING_VIEW_WAIT_KIT_DAY;
    if (group == POSTING_VIEW_GROUP_MISSED) {
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_SCHEDULED_STATE, ahead);
        posting_view_wait_kit_alert(num, POSTING_ALERT_POST_MISSED, 1u, 1u);
        posting_view_bench_alerts()->records[num].due_utc = POSTING_VIEW_WAIT_KIT_NOW + 3600;
    } else if (group == POSTING_VIEW_GROUP_LOST) {
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_STALE_STATE, ahead);
        posting_view_wait_kit_alert(num, POSTING_ALERT_APPROVAL_LOST, 1u, EDITORIAL_STALE_RULE_CHANGED);
    } else if (group == POSTING_VIEW_GROUP_NO_TIME) {
        posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_APPROVED_STATE, ahead);
    }
}

static void posting_view_wait_kit_seed_halted(uint32_t num, uint8_t kind) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[num % POSTING_ALERTS_CAP];
    posting_view_wait_kit_alert(num, kind, 1u, 1u);
    record->http_status = 500u;
    posting_view_bench_id(record->post_id, 0x10u, num);
}

static void posting_view_wait_kit_seed_queued(uint32_t num) {
    posting_content_pub *slot = &posting_view_bench_content()->pubs[num % POSTING_CONTENT_PUBS_CAP];
    memset(slot, 0, sizeof *slot);
    posting_view_bench_id(slot->pub_id, 0x30u, num);
    posting_view_bench_id(slot->post_id, 0x10u, num);
    slot->used = 1u;
    slot->revision = 1u;
    slot->channel = 1u;
    slot->sent.is_under_way = 1u;
    posting_view_bench_pubs()->records[posting_view_bench_pubs()->count - 1u].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    posting_stops_pause(&posting_view_bench_alerts()->stops, 1u, POSTING_VIEW_BENCH_BASE_US, 900u);
}

void posting_view_wait_kit_seed_stopped(uint32_t num, posting_view_wait_kit_stop kind) {
    publications_record *rec;
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(num, 1u, EDITORIAL_PUB_DUE_STATE, 0u);
    rec = &posting_view_bench_pubs()->records[posting_view_bench_pubs()->count - 1u];
    rec->due_utc = POSTING_VIEW_WAIT_KIT_NOW + 600;
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, true);
    if (kind == POSTING_VIEW_WAIT_KIT_STOP_HALTED) posting_view_wait_kit_seed_halted(num, POSTING_ALERT_CHANNEL_HALTED);
    else if (kind == POSTING_VIEW_WAIT_KIT_STOP_REFRESH) posting_view_wait_kit_seed_halted(num, POSTING_ALERT_REFRESH_FAILED);
    else if (kind == POSTING_VIEW_WAIT_KIT_STOP_OFF) posting_alerts_note_switch(posting_view_bench_alerts(), 1u, false);
    else if (kind == POSTING_VIEW_WAIT_KIT_STOP_PAUSED) posting_stops_pause(&posting_view_bench_alerts()->stops, 1u, POSTING_VIEW_BENCH_BASE_US, 900u);
    else if (kind == POSTING_VIEW_WAIT_KIT_STOP_QUEUED) posting_view_wait_kit_seed_queued(num);
    else posting_view_bench_pubs()->channels[0].enabled = 0u;
}

void posting_view_wait_kit_seed_leaving(uint32_t num, posting_view_wait_kit_leave kind) {
    pub_follow_state *follow = posting_view_bench_follow();
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_WITHDRAWN_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(num, 1u, EDITORIAL_PUB_LIVE_STATE, 0u);
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, true);
    follow->actions[follow->action_count] = (pub_follow_action){.channel = 1u, .operation = EDITORIAL_FOLLOW_OP_DELETE, .status = PUB_FOLLOW_STATUS_PENDING};
    posting_view_bench_id(follow->actions[follow->action_count].pub_id, 0x30u, num);
    follow->action_count += 1u;
    if (kind == POSTING_VIEW_WAIT_KIT_LEAVE_OFF) posting_alerts_note_switch(posting_view_bench_alerts(), 1u, false);
    else if (kind == POSTING_VIEW_WAIT_KIT_LEAVE_HALTED) posting_view_wait_kit_seed_halted(num, POSTING_ALERT_CHANNEL_HALTED);
    else if (kind == POSTING_VIEW_WAIT_KIT_LEAVE_PAUSED) posting_stops_pause(&posting_view_bench_alerts()->stops, 1u, POSTING_VIEW_BENCH_BASE_US, 900u);
    else posting_view_bench_pubs()->channels[0].enabled = 0u;
}

static void posting_view_wait_kit_seed_nowhere_post(uint32_t num, bool is_stale) {
    posting_content_state *content = posting_view_bench_content();
    editorial_post_drafted fact = {.event_start_utc = POSTING_VIEW_WAIT_KIT_NOW + POSTING_VIEW_WAIT_KIT_DAY,
                                   .revision = 1u, .text_bytes = 4u, .channel = 1u, .brand = 1u, .lang = {'e', 'n'}};
    posting_view_bench_id(fact.post_id, 0x10u, num);
    posting_approval_mark_no_event(fact.event_id);
    rigor_require(posting_content_kit_post(content, &fact, "Post"));
    rigor_require(posting_content_kit_approve(content, fact.post_id));
    if (is_stale) {
        content->posts[0].state = EDITORIAL_POST_STALE_STATE;
        content->posts[0].lost_why = POSTING_APPROVAL_SETUP_CHANGED;
    }
}

void posting_view_wait_kit_seed_nowhere(uint32_t num, bool is_stale) {
    posting_content_state *content = posting_view_bench_content();
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    content->channels[0].mode = EDITORIAL_MODE_API;
    posting_view_wait_kit_post(num, 1u, is_stale ? EDITORIAL_POST_STALE_STATE : EDITORIAL_POST_APPROVED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_seed_nowhere_post(num, is_stale);
}

static void posting_view_wait_kit_seed_held_pub(uint32_t num) {
    posting_content_pub *pub = &posting_view_bench_content()->pubs[num % POSTING_CONTENT_PUBS_CAP];
    memset(pub, 0, sizeof *pub);
    posting_view_bench_id(pub->post_id, 0x10u, num);
    posting_view_bench_id(pub->pub_id, 0x30u, num);
    pub->used = 1u;
    pub->revision = 0u;
    pub->channel = 1u;
    pub->mode = POSTING_BOOK_MODE_API;
    pub->state = POSTING_BOOK_PUB_LIVE;
}

void posting_view_wait_kit_seed_held_back(uint32_t num) {
    posting_content_state *content = posting_view_bench_content();
    posting_content_post *post = &content->posts[num % POSTING_CONTENT_POSTS_CAP];
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    content->channels[0].desc.flags = EDITORIAL_CHAN_CAN_EDIT;
    posting_view_wait_kit_event(num, POSTING_VIEW_WAIT_KIT_DAY, "Held Back");
    posting_view_wait_kit_post(num, 1u, EDITORIAL_POST_APPROVED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    memset(post, 0, sizeof *post);
    posting_view_bench_id(post->post_id, 0x10u, num);
    posting_view_bench_id(post->event_id, 0x20u, num);
    post->used = 1u;
    post->channel = 1u;
    post->revision = 1u;
    post->state = EDITORIAL_POST_APPROVED_STATE;
    post->event_start_utc = POSTING_VIEW_WAIT_KIT_NOW + POSTING_VIEW_WAIT_KIT_DAY;
    posting_view_wait_kit_seed_held_pub(num);
}

static void posting_view_wait_kit_seed_plan_posts(posting_view_wait_kit_plan kind) {
    if (kind == POSTING_VIEW_WAIT_KIT_PLAN_NO_TIME) {
        posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, 1800);
        return;
    }
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_DRAFT, 10 * POSTING_VIEW_WAIT_KIT_DAY);
    if (kind == POSTING_VIEW_WAIT_KIT_PLAN_WHOLE_WEEK) {
        posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_DRAFT, 10 * POSTING_VIEW_WAIT_KIT_DAY);
    } else if (kind == POSTING_VIEW_WAIT_KIT_PLAN_HELD) {
        posting_view_wait_kit_post(2u, 1u, EDITORIAL_POST_APPROVED_STATE, 10 * POSTING_VIEW_WAIT_KIT_DAY);
    }
}

void posting_view_wait_kit_seed_plan(posting_view_wait_kit_plan kind) {
    rules_cadence_set rhythm = {.lead_s = 3600u, .max_per_day = 1u, .channel = 1u, .pref_hour = 9u};
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    rigor_require(rules_apply_cadence(posting_view_bench_rules(), &rhythm) == RULES_OK);
    rigor_require(rules_apply_week_batch(posting_view_bench_rules(), 1u, kind == POSTING_VIEW_WAIT_KIT_PLAN_RHYTHM ? 0u : 1u) == RULES_OK);
    posting_view_wait_kit_seed_plan_posts(kind);
}

void posting_view_wait_kit_seed_side_note(uint32_t num, uint8_t channel) {
    publications_book *pubs = posting_view_bench_pubs();
    uint32_t slot;
    publications_record *rec;
    posting_view_wait_kit_channel(channel, "side", 1u, 0u);
    posting_view_bench_content()->channels[channel - 1u].mode_said = posting_channel_mode_by_descriptor(
        posting_channel_mode_by_setting(0u, POSTING_CHANNEL_MODE_MANUAL), POSTING_CHANNEL_MODE_API);
    posting_view_wait_kit_post(num, channel, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_pub(num, channel, EDITORIAL_PUB_FAILED_STATE, 0u);
    slot = pubs->count - 1u;
    rec = &pubs->records[slot];
    rec->mode = EDITORIAL_MODE_API;
    rigor_require(publications_key(rec->post_id, rec->revision, rec->channel, rec->pub_id));
    rigor_require(posting_pub_index_insert(pubs->index, rec->pub_id, slot));
    posting_view_wait_kit_pub_text(slot, "side refusal");
}

static posting_view_facts posting_view_wait_kit_quiet_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(),
                                .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(),
                                .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(),
                                .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(),
                                .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(),
                                .schedule = &posting_view_wait_kit_schedule,
                                .order = &posting_view_wait_kit_order,
                                .now_utc = POSTING_VIEW_WAIT_KIT_NOW};
}

static void posting_view_wait_kit_fold_plan(void) {
    static editorial_post_approved approved;
    static editorial_post_scheduled plan;
    editorial_rule_quiet_date date = {.local_day = rules_local_day(&posting_view_bench_rules()->zone, POSTING_VIEW_WAIT_KIT_NOW)};
    ev_head app_head = {.len = sizeof approved, .kind = EDITORIAL_POST_APPROVED, .seq = 5u};
    ev_head plan_head = {.len = sizeof plan, .kind = EDITORIAL_POST_SCHEDULED, .seq = 10u};
    ev_head date_head = {.len = sizeof date, .kind = EDITORIAL_RULE_QUIET_DATE_SET, .seq = 500u};
    approved = (editorial_post_approved){.revision = 1u, .person = 1u};
    plan = (editorial_post_scheduled){.revision = 1u, .channel = 1u, .due_utc = POSTING_VIEW_WAIT_KIT_NOW + 600};
    posting_view_bench_id(approved.post_id, 0x10u, 1u);
    posting_view_bench_id(plan.post_id, 0x10u, 1u);
    rigor_require(schedule_fold(&posting_view_wait_kit_schedule, &app_head, &approved));
    rigor_require(schedule_fold(&posting_view_wait_kit_schedule, &plan_head, &plan));
    rigor_require(rules_fold(posting_view_bench_rules(), &date_head, &date));
}

static void posting_view_wait_kit_seed_quiet_day(bool with_stopped) {
    schedule_init(&posting_view_wait_kit_schedule);
    memset(&posting_view_wait_kit_order, 0, sizeof posting_view_wait_kit_order);
    posting_view_wait_kit_fold_plan();
    if (with_stopped) {
        posting_view_wait_kit_seed_stopped(1u, POSTING_VIEW_WAIT_KIT_STOP_OFF);
        posting_view_wait_kit_order.pub_waits[0] = POSTING_VIEW_GROUP_STOPPED;
    } else {
        posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
        posting_view_wait_kit_order.post_waits[0] = POSTING_VIEW_GROUP_QUIET;
    }
}

void posting_view_wait_kit_fill_quiet(posting_view_buf *buf, bool with_stopped) {
    posting_view_facts facts = posting_view_wait_kit_quiet_facts();
    posting_order_key item = {.slot = 0u, .kind = with_stopped ? POSTING_VIEW_ROW_PUB : POSTING_VIEW_ROW_POST};
    posting_when_plan plan = {0};
    posting_view_wait_kit_seed_quiet_day(with_stopped);
    posting_view_fill_wait_row(&facts, &item, &plan, buf);
}
