#include <string.h>

#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_facts/src/posting_facts_internal.h"

change_held_why posting_facts_held_deletion(const posting_view_facts *facts, const publications_record *rec) {
    const change_held_facts held = {.alerts = facts->alerts, .follow = facts->follow, .channels = facts->pubs->channels, .now_utc = facts->now_utc};
    if (rec == NULL || rec->state != EDITORIAL_PUB_LIVE_STATE) return CHANGE_HELD_NOT;
    return change_held_of(&held, rec->pub_id, rec->channel, EDITORIAL_FOLLOW_OP_DELETE);
}

change_held_why posting_facts_held_edit(const posting_view_facts *facts, const publications_record *rec) {
    const change_held_facts held = {.alerts = facts->alerts, .follow = facts->follow, .channels = facts->pubs->channels, .now_utc = facts->now_utc};
    if (rec == NULL || rec->due_utc != 0 || rec->mode != EDITORIAL_MODE_API) return CHANGE_HELD_NOT;
    if (rec->state != EDITORIAL_PUB_DUE_STATE && rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE) return CHANGE_HELD_NOT;
    return change_held_of(&held, rec->pub_id, rec->channel, EDITORIAL_FOLLOW_OP_EDIT);
}

static change_held_why held_send(const posting_view_facts *facts, const publications_record *rec) {
    const change_held_facts held = {.alerts = facts->alerts, .follow = facts->follow, .channels = facts->pubs->channels, .now_utc = facts->now_utc};
    const change_held_why why = change_held_by_channel(&held, rec->channel);
    uint32_t slot;
    if (rec->state == EDITORIAL_PUB_DUE_STATE) return why;
    if (rec->state != EDITORIAL_PUB_IN_FLIGHT_STATE || rec->due_utc == 0) return CHANGE_HELD_NOT;
    slot = facts->content == NULL ? POSTING_BOOK_PUBS : posting_book_find_pub(facts->content->pubs, rec->pub_id);
    if (slot >= POSTING_BOOK_PUBS || facts->content->pubs[slot].sent.has_left != 0) return CHANGE_HELD_NOT;
    return facts->content->pubs[slot].sent.is_under_way != 0 ? CHANGE_HELD_QUEUED : why;
}

change_held_why posting_facts_held_send(const posting_view_facts *facts, const publications_record *rec) {
    const change_held_why why = posting_facts_held_edit(facts, rec);
    if (rec == NULL || rec->mode != EDITORIAL_MODE_API) return CHANGE_HELD_NOT;
    return why == CHANGE_HELD_NOT ? held_send(facts, rec) : why;
}

bool posting_facts_deletion_needs_person(const posting_view_facts *facts, const publications_record *rec) {
    const bool goes = pub_follow_deletion_hold(facts->pubs, facts->content, rec) == PUB_FOLLOW_HOLD_NONE;
    const change_held_why why = posting_facts_held_deletion(facts, rec);
    return why != CHANGE_HELD_NOT && !(why == CHANGE_HELD_PAUSED && goes);
}

void posting_facts_put_leaving_wait(posting_view_buf *buf, const posting_view_facts *facts, const publications_record *rec) {
    const bool goes = pub_follow_deletion_hold(facts->pubs, facts->content, rec) == PUB_FOLLOW_HOLD_NONE;
    const change_held_why why = posting_facts_held_deletion(facts, rec);
    const posting_answer_lines_leaving_wait wait = {.pub_id = rec->pub_id, .why = why,
                                                    .asks_nothing = why == CHANGE_HELD_PAUSED && goes ? 1u : 0u,
                                                    .goes_alone = goes ? 1u : 0u};
    posting_answer_lines_leaving_notice(buf, &wait);
}
