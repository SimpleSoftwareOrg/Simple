#include "systems/posting/editorial/posting_view/tests/posting_view_sent_same_kit.h"

#include <string.h>

#include "rt/require.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

uint8_t sent_same_byte(size_t value) {
    if (value > UINT8_MAX) return 0u;
    return value & UINT8_MAX;
}

uint16_t sent_same_short(uint32_t value) {
    if (value > UINT16_MAX) return 0u;
    return value & UINT16_MAX;
}

void sent_same_id(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t number) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[12] = sent_same_byte(number >> 24u);
    out[13] = sent_same_byte(number >> 16u);
    out[14] = sent_same_byte(number >> 8u);
    out[15] = sent_same_byte(number);
}

uint32_t sent_same_next(sent_same_random *random) {
    uint32_t value = random->value;
    value ^= value << 13u;
    value ^= value >> 17u;
    value ^= value << 5u;
    random->value = value;
    return value;
}

uint32_t sent_same_below(sent_same_random *random, uint32_t limit) {
    if (limit == 0u) return 0u;
    return sent_same_next(random) % limit;
}

static bool sent_same_configure(sent_same_state *state) {
    rules_zone_set zone = {.std_offset_s = 0, .dst_offset_s = 0};
    (void)state;
    if (rules_apply_zone(posting_view_bench_rules(), &zone) != RULES_OK) return false;
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_channel(2u, "pics", 1u, 1u);
    posting_view_wait_kit_channel(3u, "desk", 1u, 0u);
    sent_same_set_place(state, 1u, true);
    sent_same_set_place(state, 2u, false);
    sent_same_set_place(state, 3u, true);
    posting_alerts_note_switch(posting_view_bench_alerts(), 1u, true);
    posting_alerts_note_switch(posting_view_bench_alerts(), 2u, true);
    posting_alerts_note_switch(posting_view_bench_alerts(), 3u, true);
    posting_view_bench_alerts()->missed_limit_s = 21600u;
    return true;
}

bool sent_same_open(sent_same_state *state, uint32_t seed) {
    memset(state, 0, sizeof *state);
    if (!posting_view_bench_open(&state->bench)) return false;
    state->random.value = seed;
    return sent_same_configure(state);
}

void sent_same_reset(sent_same_state *state) {
    uint32_t seed = state->random.value;
    posting_view_bench_reset_facts(&state->bench);
    state->random.value = seed;
    state->posts = 0u;
    state->pubs = 0u;
    state->alerts = 0u;
    state->actions = 0u;
    state->marks = 0u;
    rigor_require(sent_same_configure(state));
}

static void sent_same_event_times(uint8_t event_mode, uint32_t random, int64_t *start, int64_t *entry_start) {
    if (event_mode == SENT_SAME_EVENT_AHEAD) {
        *start = SENT_SAME_NOW + SENT_SAME_DAY + (int64_t)random * 1800;
    } else if (event_mode == SENT_SAME_EVENT_RUNNING) {
        *start = SENT_SAME_NOW - 1800;
    } else if (event_mode == SENT_SAME_EVENT_OVER) {
        *start = SENT_SAME_NOW - (2 + (int64_t)random) * SENT_SAME_DAY;
    } else if (event_mode == SENT_SAME_EVENT_MOVED) {
        *start = SENT_SAME_NOW + SENT_SAME_DAY + (int64_t)random * 1800;
        *entry_start = SENT_SAME_NOW - 3 * SENT_SAME_DAY;
    } else if (event_mode == SENT_SAME_EVENT_REMOVED) {
        *entry_start = SENT_SAME_NOW - (2 + (int64_t)random) * SENT_SAME_DAY;
    } else {
        *start = random == 0u ? SENT_SAME_NOW - 3 * SENT_SAME_DAY : SENT_SAME_NOW - 1800;
    }
}

static void sent_same_event_put(sent_same_state *state, uint32_t slot, uint8_t event_mode, int64_t *entry_start) {
    posting_content_state *content = posting_view_bench_content();
    posting_content_event *event = &content->events[slot % POSTING_CONTENT_EVENTS_CAP];
    int64_t start = SENT_SAME_NOW + SENT_SAME_DAY;
    sent_same_event_times(event_mode, sent_same_below(&state->random, 3u), &start, entry_start);
    if (event_mode == SENT_SAME_EVENT_REMOVED || event_mode == SENT_SAME_EVENT_NONE) return;
    memset(event, 0, sizeof *event);
    sent_same_id(event->event_id, 0x20u, slot + 1u);
    event->used = 1u;
    event->has_core = 1u;
    event->status = POSTING_CONTENT_STATUS_PUBLISHED;
    event->start_utc = start;
    event->end_utc = event_mode == SENT_SAME_EVENT_NO_END ? 0 : start + 3600;
    *entry_start = start;
}

static void sent_same_content_post(sent_same_state *state, uint32_t slot) {
    posts_entry *entry = &posting_view_bench_posts()->entries[slot];
    posting_content_state *content = posting_view_bench_content();
    editorial_post_drafted fact = {.event_start_utc = entry->event_start_utc,
                                   .revision = entry->revision, .text_bytes = entry->text_bytes,
                                   .channel = entry->channel, .brand = 1u, .kind = 0u,
                                   .image_count = entry->image_count, .lang = {'e', 'n'}};
    memcpy(fact.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    memcpy(fact.event_id, entry->event_id, EDITORIAL_ID_BYTES);
    if (!posting_content_kit_post(content, &fact, "Post body")) return;
    rigor_require(posting_content_kit_approve(content, entry->post_id) ||
                  posting_content_kit_misses_event(content, entry->post_id));
    {
        uint32_t found = posting_book_find_post(content->posts, entry->post_id);
        if (found < POSTING_CONTENT_POSTS_CAP) content->posts[found].state = entry->state;
        if (found < POSTING_CONTENT_POSTS_CAP && sent_same_below(&state->random, 6u) == 0u) {
            content->posts[found].state = EDITORIAL_POST_STALE_STATE;
        }
    }
}

static void sent_same_fill_post_row(posts_entry *entry, const sent_same_post_spec *spec, uint32_t slot) {
    memset(entry, 0, sizeof *entry);
    sent_same_id(entry->post_id, 0x10u, slot + 1u);
    sent_same_id(entry->event_id, 0x20u, slot + 1u);
    entry->state = spec->post_state;
    entry->channel = spec->channel;
    entry->brand = 1u;
    entry->revision = spec->revision;
    entry->wanted_revision = spec->wanted_revision;
    entry->created_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)slot * 1000000;
    entry->updated_us = entry->created_us;
    entry->lang[0] = 'e';
    entry->lang[1] = 'n';
    entry->text_bytes = 9u;
    entry->due_utc = SENT_SAME_NOW + 600;
}

static void sent_same_without_event(posts_entry *entry) {
    posting_approval_mark_no_event(entry->event_id);
    entry->event_start_utc = 0;
}

uint32_t sent_same_add_post(sent_same_state *state, const sent_same_post_spec *spec) {
    posts_state *posts = posting_view_bench_posts();
    uint32_t slot = posts->count;
    posts_entry *entry;
    int64_t start = SENT_SAME_NOW + SENT_SAME_DAY;
    if (slot >= POSTS_CAP || state->posts >= SENT_SAME_MAX_POSTS) return POSTS_CAP;
    entry = &posts->entries[slot];
    sent_same_fill_post_row(entry, spec, slot);
    memcpy(posts->texts[slot], "Post body", 9u);
    sent_same_event_put(state, slot, spec->event_mode, &start);
    entry->event_start_utc = start;
    if (spec->event_mode == SENT_SAME_EVENT_NONE) sent_same_without_event(entry);
    posts->count += 1u;
    state->posts += 1u;
    sent_same_content_post(state, slot);
    return slot;
}

static void sent_same_fill_pub_meta(sent_same_state *state, const sent_same_pub_spec *spec,
                                    publications_record *rec, uint32_t slot) {
    rec->revision = spec->revision;
    rec->channel = spec->channel;
    rec->state = spec->pub_state;
    rec->reason = spec->reason;
    rec->mode = EDITORIAL_MODE_API;
    rec->due_utc = SENT_SAME_NOW + 600;
    rec->changed_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)slot * 1000000;
    rec->call_seq = (uint64_t)sent_same_next(&state->random);
    rec->person = sent_same_below(&state->random, 77u);
    rec->attempt = sent_same_short(sent_same_below(&state->random, 4u));
    rec->confirmed = sent_same_byte(sent_same_below(&state->random, 2u));
    rec->retryable = sent_same_byte(sent_same_below(&state->random, 2u));
    rec->is_number_typed = sent_same_byte(sent_same_below(&state->random, 2u));
    rec->actor = sent_same_below(&state->random, 2u) == 0u ? EDITORIAL_PUB_ACTOR_PERSON : EDITORIAL_PUB_ACTOR_SYSTEM;
}

static bool sent_same_fill_pub_row(sent_same_state *state, const sent_same_pub_spec *spec, uint32_t slot) {
    publications_book *pubs = posting_view_bench_pubs();
    uint8_t post_id[EDITORIAL_ID_BYTES];
    publications_record *rec = &pubs->records[slot];
    sent_same_id(post_id, 0x10u, spec->post_number);
    memset(rec, 0, sizeof *rec);
    memcpy(rec->post_id, post_id, EDITORIAL_ID_BYTES);
    if (!publications_key(post_id, spec->revision, spec->channel, rec->pub_id)) return false;
    sent_same_fill_pub_meta(state, spec, rec, slot);
    rigor_require(posting_pub_index_insert(pubs->index, rec->pub_id, slot));
    return true;
}

static void sent_same_fill_content_pub(uint32_t slot, const publications_record *rec) {
    posting_content_state *content = posting_view_bench_content();
    posting_content_pub *held = &content->pubs[slot];
    memset(held, 0, sizeof *held);
    held->used = 1u;
    memcpy(held->pub_id, rec->pub_id, EDITORIAL_ID_BYTES);
    memcpy(held->post_id, rec->post_id, EDITORIAL_ID_BYTES);
    held->revision = rec->revision;
    held->channel = rec->channel;
    held->state = rec->state;
    held->due_utc = rec->due_utc;
    held->deletion = POSTING_BOOK_DELETION_NONE;
    held->is_closed = 0u;
    held->is_replaced = 0u;
    held->mode = rec->mode;
    held->wait_reason = rec->reason;
}

uint32_t sent_same_add_pub(sent_same_state *state, const sent_same_pub_spec *spec) {
    publications_book *pubs = posting_view_bench_pubs();
    uint32_t slot = pubs->count;
    if (slot >= PUBLICATIONS_CAP || state->pubs >= SENT_SAME_MAX_PUBS) return PUBLICATIONS_CAP;
    if (!sent_same_fill_pub_row(state, spec, slot)) return PUBLICATIONS_CAP;
    pubs->count += 1u;
    state->pubs += 1u;
    sent_same_fill_content_pub(slot, &pubs->records[slot]);
    return slot;
}

void sent_same_content_mismatch(sent_same_state *state, uint32_t pub_slot, uint8_t content_state, uint8_t deletion) {
    posting_content_state *content = posting_view_bench_content();
    if (pub_slot >= PUBLICATIONS_CAP) return;
    content->pubs[pub_slot].state = content_state;
    content->pubs[pub_slot].deletion = deletion;
    content->pubs[pub_slot].is_lost = sent_same_below(&state->random, 3u) == 0u ? 1u : 0u;
    content->pubs[pub_slot].sent.is_under_way = sent_same_below(&state->random, 5u) == 0u ? 1u : 0u;
}

static void sent_same_live_marks(posting_content_state *content, uint32_t post_slot) {
    const posts_entry *entry = &posting_view_bench_posts()->entries[post_slot];
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_PUBS_CAP; slot++) {
        const posting_content_pub *pub = &content->pubs[slot];
        if (pub->used == 0u || pub->state != EDITORIAL_PUB_LIVE_STATE || pub->is_closed != 0u || pub->is_replaced != 0u) continue;
        if (pub->channel != entry->channel || memcmp(pub->post_id, entry->post_id, EDITORIAL_ID_BYTES) != 0) continue;
        if (pub->revision >= entry->revision) content->posts[post_slot].is_live = 1u;
        else if (content->posts[post_slot].older_live == 0u) content->posts[post_slot].older_live = 1u;
    }
}

void sent_same_finish_content(sent_same_state *state) {
    posting_content_state *content = posting_view_bench_content();
    (void)state;
    uint32_t count = posting_view_bench_posts()->count;
    if (count > POSTING_CONTENT_POSTS_CAP) count = POSTING_CONTENT_POSTS_CAP;
    for (uint32_t slot = 0u; slot < count; slot++) {
        uint32_t found = posting_book_find_post(content->posts, posting_view_bench_posts()->entries[slot].post_id);
        if (found >= POSTING_CONTENT_POSTS_CAP) continue;
        sent_same_live_marks(content, found);
    }
}

static void sent_same_fill_alert_subject(posting_alert_record *record, const sent_same_alert_spec *spec) {
    sent_same_id(record->post_id, 0x10u, spec->post_number);
    if (spec->subject_pub != 0u && spec->subject_number < posting_view_bench_pubs()->count) {
        memcpy(record->subject, posting_view_bench_pubs()->records[spec->subject_number].pub_id, EDITORIAL_ID_BYTES);
    } else {
        sent_same_id(record->subject, 0x10u, spec->subject_number);
    }
}

void sent_same_add_alert(sent_same_state *state, const sent_same_alert_spec *spec) {
    posting_alerts_state *alerts = posting_view_bench_alerts();
    uint32_t slot = state->alerts;
    posting_alert_record *record;
    if (slot >= POSTING_ALERTS_CAP) return;
    record = &alerts->records[slot];
    memset(record, 0, sizeof *record);
    sent_same_fill_alert_subject(record, spec);
    record->active = spec->active ? 1u : 0u;
    record->kind = spec->kind;
    record->channel = spec->channel;
    record->reason = spec->reason;
    record->count = 1u;
    record->last_us = POSTING_VIEW_BENCH_BASE_US;
    record->due_utc = SENT_SAME_NOW - SENT_SAME_DAY;
    record->limit_s = 21600u;
    state->alerts += 1u;
}

void sent_same_add_follow_action(sent_same_state *state, uint32_t pub_slot, uint8_t channel, uint8_t status) {
    pub_follow_state *follow = posting_view_bench_follow();
    uint32_t slot = follow->action_count;
    pub_follow_action *action;
    if (slot >= PUB_FOLLOW_ACTION_CAP || pub_slot >= posting_view_bench_pubs()->count) return;
    action = &follow->actions[slot];
    memset(action, 0, sizeof *action);
    memcpy(action->pub_id, posting_view_bench_pubs()->records[pub_slot].pub_id, EDITORIAL_ID_BYTES);
    memcpy(action->post_id, posting_view_bench_pubs()->records[pub_slot].post_id, EDITORIAL_ID_BYTES);
    action->channel = channel;
    action->operation = EDITORIAL_FOLLOW_OP_DELETE;
    action->status = status;
    follow->action_count += 1u;
    state->actions += 1u;
}

void sent_same_add_follow_mark(sent_same_state *state, uint32_t pub_slot, uint8_t channel, uint8_t mark_state) {
    pub_follow_state *follow = posting_view_bench_follow();
    uint32_t slot = follow->mark_count;
    pub_follow_mark *mark;
    if (slot >= PUB_FOLLOW_MARK_CAP || pub_slot >= posting_view_bench_pubs()->count) return;
    mark = &follow->marks[slot];
    memset(mark, 0, sizeof *mark);
    memcpy(mark->pub_id, posting_view_bench_pubs()->records[pub_slot].pub_id, EDITORIAL_ID_BYTES);
    mark->channel = channel;
    mark->state = mark_state;
    mark->used = 1u;
    follow->mark_count += 1u;
    state->marks += 1u;
}

void sent_same_add_quiet_today(sent_same_state *state) {
    editorial_rule_quiet_date date = {.local_day = rules_local_day(&posting_view_bench_rules()->zone, SENT_SAME_NOW)};
    ev_head head = {.len = sizeof date, .kind = EDITORIAL_RULE_QUIET_DATE_SET, .seq = 500u + (uint64_t)state->alerts};
    (void)state;
    rigor_require(rules_fold(posting_view_bench_rules(), &head, &date));
}

void sent_same_add_plan(uint32_t post_number, uint8_t channel, uint32_t revision, uint8_t fired) {
    schedule_state *schedule = posting_view_bench_schedule();
    uint32_t slot = schedule->post_count;
    schedule_entry *entry;
    if (slot >= SCHEDULE_POSTS_CAP) return;
    entry = &schedule->entries[slot];
    memset(entry, 0, sizeof *entry);
    sent_same_id(entry->post_id, 0x10u, post_number);
    entry->due_utc = SENT_SAME_NOW + 600;
    entry->revision = revision;
    entry->state = EDITORIAL_POST_SCHEDULED_STATE;
    entry->channel = channel;
    entry->fired = fired;
    schedule->planned_at[slot] = 1u;
    schedule->post_count += 1u;
}

void sent_same_set_place(sent_same_state *state, uint8_t channel, bool present) {
    posting_route_ids *ids = &posting_view_bench_content()->places.channel_route_ids[channel - 1u];
    static const char chat[] = "-1001234";
    (void)state;
    memset(ids, 0, sizeof *ids);
    if (!present) return;
    ids->present = 1u;
    ids->channel = channel;
    ids->count = 1u;
    ids->items[0].kind = EDITORIAL_ROUTE_ID_CHAT;
    ids->items[0].len = sent_same_byte(sizeof chat - 1u);
    memcpy(ids->items[0].value, chat, sizeof chat - 1u);
}

void sent_same_disable_channel(sent_same_state *state, uint8_t channel) {
    (void)state;
    posting_view_bench_pubs()->channels[channel - 1u].enabled = 0u;
    posting_view_bench_content()->channels[channel - 1u].enabled = 0u;
}

void sent_same_manual_channel(sent_same_state *state, uint8_t channel) {
    posting_content_channel *meta = &posting_view_bench_content()->channels[channel - 1u];
    (void)state;
    meta->desc.mode = EDITORIAL_MODE_MANUAL;
    meta->mode = EDITORIAL_MODE_MANUAL;
}

void sent_same_part_books(sent_same_state *state) {
    posting_content_state *content = posting_view_bench_content();
    for (uint32_t slot = 0u; slot < posting_view_bench_posts()->count; slot++) {
        const uint32_t found = posting_book_find_post(content->posts, posting_view_bench_posts()->entries[slot].post_id);
        if (found >= POSTING_CONTENT_POSTS_CAP) continue;
        if (sent_same_below(&state->random, 12u) == 0u) content->posts[found].revision += 1u;
        if (sent_same_below(&state->random, 12u) == 0u) content->posts[found].is_live ^= 1u;
    }
    for (uint32_t slot = 0u; slot < posting_view_bench_pubs()->count; slot++) {
        if (sent_same_below(&state->random, 12u) == 0u) content->pubs[slot].state = EDITORIAL_PUB_DUE_STATE;
    }
}

void sent_same_invalidate_approval(sent_same_state *state, uint32_t post_slot) {
    posting_content_state *content = posting_view_bench_content();
    uint32_t found;
    (void)state;
    found = posting_book_find_post(content->posts, posting_view_bench_posts()->entries[post_slot].post_id);
    if (found >= POSTING_CONTENT_POSTS_CAP) return;
    content->posts[found].has_approval = 0u;
    content->posts[found].lost_why = POSTING_APPROVAL_CONTENT_CHANGED;
    content->posts[found].approval_form = 0u;
}
