#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

#include "systems/posting/editorial/posting_sent/posting_sent.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"

static bool settled_by_post(const posting_view_facts *facts, const publications_record *rec) {
    const posts_entry *entry = posts_find(facts->posts, rec->post_id);
    if (entry == NULL || rec->state != EDITORIAL_PUB_FAILED_STATE) return false;
    if (rec->mode != EDITORIAL_MODE_MANUAL && rec->actor == EDITORIAL_PUB_ACTOR_PERSON) return true;
    if (entry->revision != rec->revision || entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE) return true;
    if (entry->state != EDITORIAL_POST_SCHEDULED_STATE) return false;
    return entry->due_utc != rec->due_utc || posting_view_is_missed_post(facts, entry);
}

static bool is_closed_pub(const posting_view_facts *facts, const publications_record *rec) {
    return posting_rows_closed(facts, posts_find(facts->posts, rec->post_id), rec);
}

static uint8_t begun_or(const posting_view_facts *facts, const posts_entry *entry, uint8_t group) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_is_ahead(&books, entry, facts->now_utc) ? group : POSTING_VIEW_GROUP_BEGUN;
}

static uint8_t group_of_unsent(const posting_view_facts *facts, const publications_record *rec) {
    const post_known_books books = posting_facts_books(facts);
    if (rec->state == EDITORIAL_PUB_LIVE_STATE) {
        if (resolve_case_seen_not_found(facts->follow, facts->alerts, rec->pub_id, rec->channel)) return POSTING_VIEW_GROUP_WAITS;
        return post_known_held_group(&books, rec, facts->now_utc);
    }
    if (rec->state != EDITORIAL_PUB_DUE_STATE && rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE) return POSTING_VIEW_GROUP_NONE;
    return is_closed_pub(facts, rec) ? POSTING_VIEW_GROUP_NONE : post_known_held_group(&books, rec, facts->now_utc);
}

uint8_t posting_view_group_of_pub(const posting_view_facts *facts, const publications_record *rec) {
    if (pub_follow_lost_is_moot(facts->follow, rec)) return POSTING_VIEW_GROUP_NONE;
    if (rec->state == EDITORIAL_PUB_UNKNOWN_STATE) return POSTING_VIEW_GROUP_UNKNOWN;
    if (rec->state == EDITORIAL_PUB_WAITS_PERSON_STATE) {
        return rec->reason == EDITORIAL_WAIT_MANUAL ? POSTING_VIEW_GROUP_PACKS : POSTING_VIEW_GROUP_WAITS;
    }
    if (rec->state != EDITORIAL_PUB_FAILED_STATE) return group_of_unsent(facts, rec);
    if (settled_by_post(facts, rec) || is_closed_pub(facts, rec)) return POSTING_VIEW_GROUP_NONE;
    if (posting_facts_is_held_back(facts, posts_find(facts->posts, rec->post_id))) return POSTING_VIEW_GROUP_NONE;
    return begun_or(facts, posts_find(facts->posts, rec->post_id), POSTING_VIEW_GROUP_FAILED);
}

static bool post_is_held(const posting_view_facts *facts, const posts_entry *entry) {
    week_batch_counts counts;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE && entry->state != EDITORIAL_POST_SCHEDULED_STATE) {
        return false;
    }
    return posting_view_facts_post_held(facts, entry, &counts);
}

static uint8_t group_of_text(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    if (post_known_only_place_changed(&books, entry)) return POSTING_VIEW_GROUP_NONE;
    if (posting_view_lacks_picture(facts, entry)) return POSTING_VIEW_GROUP_PICTURES;
    if (posting_facts_lost_its_place(facts, entry)) return POSTING_VIEW_GROUP_NOWHERE;
    if (posting_view_is_lost_plan(facts, entry)) return POSTING_VIEW_GROUP_LOST;
    if (post_known_is_kept(&books, entry)) return POSTING_VIEW_GROUP_KEPT;
    return entry->state == EDITORIAL_POST_DRAFT ? POSTING_VIEW_GROUP_DRAFTS : POSTING_VIEW_GROUP_STALE;
}

static uint8_t group_of_late(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    return post_known_own_pub(&books, entry) != NULL ? POSTING_VIEW_GROUP_NONE : POSTING_VIEW_GROUP_BEGUN;
}

bool posting_view_own_pub_has_group(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    const publications_record *rec = post_known_own_pub(&books, entry);
    return rec != NULL && facts->order->pub_waits[rec - facts->pubs->records] != POSTING_VIEW_GROUP_NONE;
}

static uint8_t group_of_unscheduled(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    if (posting_facts_waits_for_its_day(facts, entry)) return POSTING_VIEW_GROUP_QUIET;
    if (entry->state != EDITORIAL_POST_APPROVED_STATE || post_known_own_pub(&books, entry) != NULL) return POSTING_VIEW_GROUP_NONE;
    return posting_view_is_lost_plan(facts, entry) ? POSTING_VIEW_GROUP_LOST : POSTING_VIEW_GROUP_NO_TIME;
}

static uint8_t group_of_approved(const posting_view_facts *facts, const posts_entry *entry) {
    const post_known_books books = posting_facts_books(facts);
    if (post_known_own_pub(&books, entry) == NULL && posting_facts_is_too_long(facts, entry)) return POSTING_VIEW_GROUP_HELD_BACK;
    if (posting_facts_is_held_back(facts, entry) && !posting_facts_goes_nowhere(facts, entry)) return POSTING_VIEW_GROUP_HELD_BACK;
    if (post_is_held(facts, entry)) return POSTING_VIEW_GROUP_HELD;
    if (posting_facts_goes_nowhere(facts, entry)) return POSTING_VIEW_GROUP_NOWHERE;
    return group_of_unscheduled(facts, entry);
}

uint8_t posting_view_group_of_post(const posting_view_facts *facts, const posts_entry *entry) {
    uint8_t group;
    if (posting_rows_too_late(facts, entry)) return group_of_late(facts, entry);
    if (posting_rows_closed(facts, entry, NULL)) return POSTING_VIEW_GROUP_NONE;
    if (posting_view_is_missed_post(facts, entry)) return begun_or(facts, entry, POSTING_VIEW_GROUP_MISSED);
    if (entry->state == EDITORIAL_POST_DRAFT || entry->state == EDITORIAL_POST_STALE_STATE) return group_of_text(facts, entry);
    group = group_of_approved(facts, entry);
    if (group != POSTING_VIEW_GROUP_NONE) return group;
    if (!posting_view_own_pub_has_group(facts, entry) && posting_facts_not_sent(facts, entry)) return POSTING_VIEW_GROUP_NOT_SENT;
    return POSTING_VIEW_GROUP_NONE;
}

static uint8_t posting_view_wait_of_pub(const posting_view_facts *facts, uint32_t slot) {
    if (posting_sent_pub_is_finished(&facts->order->sent, slot)) return POSTING_VIEW_GROUP_NONE;
    return posting_view_group_of_pub(facts, &facts->pubs->records[slot]);
}

static uint8_t posting_view_wait_of_post(const posting_view_facts *facts, uint32_t slot) {
    const posts_entry *entry = &facts->posts->entries[slot];
    if (entry->state < EDITORIAL_POST_DRAFT || entry->state > EDITORIAL_POST_SCHEDULED_STATE) return POSTING_VIEW_GROUP_NONE;
    if (posting_sent_is_finished(&facts->order->sent, facts->posts, slot)) return POSTING_VIEW_GROUP_NONE;
    return posting_view_group_of_post(facts, entry);
}

static void note_open_plans(const posting_view_facts *facts) {
    if (facts->schedule == NULL) return;
    for (uint32_t slot = 0; slot < SCHEDULE_POSTS_CAP; slot++) {
        const schedule_entry *plan = &facts->schedule->entries[slot];
        if (plan->state != EDITORIAL_POST_SCHEDULED_STATE || plan->fired == SCHEDULE_FIRED) continue;
        posting_sent_note_open_plan(&facts->order->sent, facts->posts, plan->post_id);
    }
}

void posting_view_note_waiting(const posting_view_facts *facts) {
    const post_known_books books = posting_facts_books(facts);
    posting_answer_lines_note_told(facts->alerts, facts->posts, facts->order->post_told);
    posting_sent_fill(&facts->order->sent, &books);
    note_open_plans(facts);
    for (uint32_t slot = 0; slot < PUBLICATIONS_CAP; slot++) facts->order->pub_waits[slot] = posting_view_wait_of_pub(facts, slot);
    for (uint32_t slot = 0; slot < POSTS_CAP; slot++) facts->order->post_waits[slot] = posting_view_wait_of_post(facts, slot);
}
