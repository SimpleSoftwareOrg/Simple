#include <string.h>

#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

typedef enum posting_watch_held_kind {
    POSTING_WATCH_HELD_NONE = 0,
    POSTING_WATCH_HELD_WAIT = 1,
    POSTING_WATCH_HELD_LATE = 2,
    POSTING_WATCH_HELD_EDIT = 3,
    POSTING_WATCH_HELD_REFUSED = 4,
    POSTING_WATCH_HELD_BY_HAND = 5,
    POSTING_WATCH_HELD_QUIET = 6
} posting_watch_held_kind;

static uint32_t posting_watch_rank_posts(const posting_view_facts *facts) {
    const post_known_books books = posting_facts_books(facts);
    uint32_t shown = 0;
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) {
        const posts_entry *entry = &facts->posts->entries[slot];
        const bool is_shown = posting_watch_alerts_nowhere(facts, entry) || posting_facts_alerts_held_back(facts, entry);
        facts->order->post_rank[slot] = is_shown ? post_known_rank(&books, entry, facts->now_utc) : POSTING_ORDER_HIDDEN;
        shown += is_shown ? 1u : 0u;
    }
    return shown;
}

uint8_t posting_watch_send_gate(const posting_view_facts *facts, uint8_t channel) {
    uint8_t gate = 0u;
    const publications_channel *pub_chan;
    if (facts->pubs == NULL || channel == 0u || channel > EDITORIAL_CHANNELS_MAX) return 0u;
    const goes_out_facts goes = {
        .content = facts->content,
        .held = {.alerts = facts->alerts, .channels = facts->pubs->channels, .now_utc = facts->now_utc}
    };
    pub_chan = posting_pub_channel_of(facts->pubs->channels, channel);
    if (pub_chan != NULL && pub_chan->enabled == 0u) gate |= POSTING_SHUT_DISABLED;
    if (facts->alerts != NULL && posting_alerts_switched_off(facts->alerts, channel)) gate |= POSTING_SHUT_OFF;
    if (facts->content != NULL && goes_out_key_of(&goes, channel) == GOES_OUT_KEY_MISSING) gate |= POSTING_SHUT_NO_KEY;
    return gate;
}

static bool posting_watch_edit_waits(const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    const pub_follow_action *action;
    const posts_entry *entry;
    if (rec->state != EDITORIAL_PUB_DUE_STATE && rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE) return false;
    action = facts->follow == NULL ? NULL : pub_follow_action_for(facts->follow, rec->pub_id, rec->channel);
    if (action == NULL || action->operation != EDITORIAL_FOLLOW_OP_EDIT || !pub_follow_waits_to_leave(action)) return false;
    entry = posts_find(facts->posts, rec->post_id);
    if (entry == NULL || !posting_facts_is_online(facts, rec->post_id)) return false;
    return post_known_phase(&books, entry, facts->now_utc) != POSTING_PHASE_OVER;
}

static posting_watch_held_kind posting_watch_held_if_open(const posting_view_facts *facts, const publications_record *rec,
                                                         posting_watch_held_kind kind) {
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    const goes_out_facts goes = {.content = facts->content, .rules = facts->rules, .refuses = rules_refuse_text,
                                 .held = {.alerts = facts->alerts, .channels = facts->pubs->channels, .now_utc = facts->now_utc}};
    goes_out_plan plan;
    goes_out_why why;
    if (entry == NULL || facts->content == NULL) return kind;
    if (entry->state == EDITORIAL_POST_REJECTED_STATE || entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return POSTING_WATCH_HELD_NONE;
    plan = (goes_out_plan){.post_id = entry->post_id, .due_utc = entry->due_utc, .channel = entry->channel,
                           .is_quiet = posting_facts_waits_for_its_day(facts, entry) ? 1u : 0u};
    why = goes_out_when_open(&goes, &plan);
    if (why == GOES_OUT_OLD_ONLINE && !posting_facts_breaks_a_rule(facts, rec)) return POSTING_WATCH_HELD_NONE;
    return why == GOES_OUT_BY_ITSELF ? kind : POSTING_WATCH_HELD_REFUSED;
}

static posting_watch_held_kind posting_watch_held_post_kind(const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    const uint8_t group = post_known_held_group(&books, rec, facts->now_utc);
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    if (group != POSTING_VIEW_GROUP_STOPPED && group != POSTING_VIEW_GROUP_DISABLED) return POSTING_WATCH_HELD_NONE;
    if (posting_rows_closed(facts, entry, rec)) return POSTING_WATCH_HELD_NONE;
    if (post_known_pub_has_begun(&books, rec, facts->now_utc) || posting_missed_is_late(rec->due_utc, facts->now_utc, facts->alerts->missed_limit_s)) {
        return POSTING_WATCH_HELD_LATE;
    }
    if (rec->due_utc > facts->now_utc) return POSTING_WATCH_HELD_NONE;
    return posting_watch_held_if_open(facts, rec, posting_facts_goes_out_on_a_quiet_day(facts, rec) ? POSTING_WATCH_HELD_QUIET
                                                                                                      : POSTING_WATCH_HELD_WAIT);
}

static bool posting_watch_still_wants_the_text(const posts_entry *entry) {
    return entry != NULL && (entry->state == EDITORIAL_POST_APPROVED_STATE || entry->state == EDITORIAL_POST_SCHEDULED_STATE);
}

static bool posting_watch_waits_for_a_person(const posting_view_facts *facts, const publications_record *rec) {
    const change_held_facts held = {.alerts = facts->alerts, .channels = facts->pubs->channels, .now_utc = facts->now_utc};
    if (rec->due_utc != 0 || !posting_watch_edit_waits(facts, rec)) return false;
    if (!posting_watch_still_wants_the_text(posts_find(facts->posts, rec->post_id))) return false;
    if (!posting_facts_corrects_by_hand(facts, rec)) return false;
    if (change_held_by_channel(&held, rec->channel) != CHANGE_HELD_NOT) return true;
    return (posting_watch_send_gate(facts, rec->channel) & POSTING_SHUT_NO_KEY) != 0u;
}

static bool posting_watch_is_settled(const posting_view_facts *facts, const publications_record *rec) {
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    if (rec->state == EDITORIAL_PUB_LIVE_STATE || rec->mode != EDITORIAL_MODE_API) return true;
    return entry != NULL && entry->revision > rec->revision;
}

static posting_watch_held_kind posting_watch_held_kind_of(const posting_view_facts *facts, const publications_record *rec) {
    uint8_t gate;
    if (rec->channel == 0u || rec->channel > EDITORIAL_CHANNELS_MAX) return POSTING_WATCH_HELD_NONE;
    if (posting_watch_is_settled(facts, rec)) return POSTING_WATCH_HELD_NONE;
    if (posting_watch_waits_for_a_person(facts, rec)) return POSTING_WATCH_HELD_BY_HAND;
    if (posting_alerts_stop_of(facts->alerts, rec->channel) != NULL) return POSTING_WATCH_HELD_NONE;
    if (rec->due_utc != 0) return posting_watch_held_post_kind(facts, rec);
    gate = posting_watch_send_gate(facts, rec->channel);
    if (gate == 0u || !posting_watch_edit_waits(facts, rec)) return POSTING_WATCH_HELD_NONE;
    return posting_watch_held_if_open(facts, rec, POSTING_WATCH_HELD_EDIT);
}

static bool posting_watch_goes_when_opened(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *rec = entry == NULL ? NULL : post_known_own_pub(&books, entry);
    const posting_watch_held_kind kind = rec == NULL ? POSTING_WATCH_HELD_NONE : posting_watch_held_kind_of(facts, rec);
    if (kind == POSTING_WATCH_HELD_WAIT || kind == POSTING_WATCH_HELD_EDIT) return true;
    if (entry == NULL || entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    return rec == NULL || (rec->due_utc > facts->now_utc && !posting_watch_is_settled(facts, rec));
}

uint8_t posting_watch_opens_first(const posting_view_facts *facts, const posts_entry *entry, uint8_t channel) {
    const uint8_t gate = posting_watch_send_gate(facts, channel);
    return gate != 0u && posting_watch_goes_when_opened(facts, entry) ? 0u : gate;
}

bool posting_watch_is_held_item(const posting_view_facts *facts, const publications_record *rec) {
    return posting_watch_held_kind_of(facts, rec) != POSTING_WATCH_HELD_NONE;
}

static bool posting_watch_leads_channel(const posting_view_facts *facts, const publications_record *rec, uint32_t *told) {
    const uint32_t mark = 1u << (rec->channel % 32u);
    if ((*told & mark) != 0 || !posting_watch_is_held_item(facts, rec)) return false;
    *told |= mark;
    return true;
}

static void posting_watch_note_held(const posting_view_facts *facts, const publications_record *rec,
                                    posting_watch_held_kind kind, missed_words_held *held) {
    const post_known_books books = posting_facts_books(facts);
    held->count += 1u;
    held->waiting += kind == POSTING_WATCH_HELD_WAIT ? 1u : 0u;
    held->edits += kind == POSTING_WATCH_HELD_EDIT ? 1u : 0u;
    held->refused += kind == POSTING_WATCH_HELD_REFUSED ? 1u : 0u;
    held->by_hand += kind == POSTING_WATCH_HELD_BY_HAND ? 1u : 0u;
    held->quiet += kind == POSTING_WATCH_HELD_QUIET ? 1u : 0u;
    if (kind != POSTING_WATCH_HELD_LATE) return;
    held->late += 1u;
    held->ahead += post_known_pub_has_begun(&books, rec, facts->now_utc) ? 0u : 1u;
}

static void posting_watch_put_held_too_late(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *first) {
    const uint8_t gate = posting_watch_send_gate(facts, first->channel);
    missed_words_held held = {
        .channel = first->channel,
        .is_disabled = (gate & POSTING_SHUT_DISABLED) != 0u,
        .no_key = (gate & POSTING_SHUT_NO_KEY) != 0u
    };
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        const posting_watch_held_kind kind = rec->channel == first->channel ? posting_watch_held_kind_of(facts, rec) : POSTING_WATCH_HELD_NONE;
        if (kind != POSTING_WATCH_HELD_NONE) posting_watch_note_held(facts, rec, kind, &held);
    }
    missed_words_too_late(buf, &held);
}

static uint32_t posting_watch_rank_pubs(const posting_view_facts *facts) {
    const post_known_books books = posting_facts_books(facts);
    uint32_t shown = 0;
    uint32_t told = 0;
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) {
        const publications_record *rec = &facts->pubs->records[slot];
        const bool is_shown = posting_watch_is_leaving(facts, rec) || posting_watch_leads_channel(facts, rec, &told);
        facts->order->pub_rank[slot] = is_shown ? post_known_rank(&books, posts_find(facts->posts, rec->post_id), facts->now_utc)
                                                : POSTING_ORDER_HIDDEN;
        shown += is_shown ? 1u : 0u;
    }
    return shown;
}

uint32_t posting_watch_more_alerts(const posting_watch_ctx *ctx) {
    const uint32_t posts = posting_watch_rank_posts(&ctx->facts);
    const uint32_t pubs = posting_watch_rank_pubs(&ctx->facts);
    return posts + pubs + posting_watch_rank_planned(ctx);
}

static void posting_watch_put_pub(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    buf->shut = posting_watch_send_gate(facts, rec->channel);
    if (posting_watch_is_leaving(facts, rec)) posting_watch_put_leaving_alert(buf, facts, rec);
    else posting_watch_put_held_too_late(buf, facts, rec);
}

void posting_watch_more_put(posting_view_buf *buf, const posting_watch_ctx *ctx, uint32_t slot) {
    const posting_view_facts *facts = &ctx->facts;
    const posts_entry *entry;
    if (slot >= POSTING_WATCH_SLOT_PLANNED) {
        posting_watch_put_planned_alert(buf, ctx, slot - POSTING_WATCH_SLOT_PLANNED);
        return;
    }
    if (slot >= POSTING_WATCH_SLOT_PUB) {
        posting_watch_put_pub(buf, facts, &facts->pubs->records[slot - POSTING_WATCH_SLOT_PUB]);
        return;
    }
    entry = &facts->posts->entries[slot - POSTING_WATCH_SLOT_POST];
    buf->shut = posting_watch_opens_first(facts, entry, entry->channel);
    if (posting_watch_alerts_nowhere(facts, entry)) posting_watch_put_nowhere_alert(buf, facts, entry);
    else posting_watch_put_held_back_alert(buf, facts, entry);
}
