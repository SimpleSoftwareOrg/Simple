#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/pub_follow/src/pub_follow_internal.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

static bool is_live_of(const publications_record *record, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    return record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE && memcmp(record->post_id, post_id, EDITORIAL_ID_BYTES) == 0;
}

static bool is_change_without_number(const publications_record *record) {
    return record->due_utc == 0 && record->remote_id_bytes == 0;
}

static const publications_record *record_before(const publications_book *book, const publications_record *record) {
    const publications_record *best = NULL;
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *other = publications_at(book, index);
        if (!is_live_of(other, record->post_id) || other->channel != record->channel || other->revision >= record->revision) continue;
        if (!is_change_without_number(other) && (best == NULL || other->revision > best->revision)) best = other;
    }
    return best;
}

static const publications_record *source_of(const publications_book *book, const publications_record *record) {
    return is_change_without_number(record) ? record_before(book, record) : record;
}

bool pub_follow_number_is_typed(const publications_book *book, const publications_record *record) {
    const publications_record *source = source_of(book, record);
    return source != NULL && source->remote_id_bytes != 0 && source->is_number_typed != 0;
}

core_str_t pub_follow_typed_number_of(const publications_book *book, const publications_record *record) {
    if (!pub_follow_number_is_typed(book, record)) return (core_str_t){NULL, 0};
    return message_number_shown(publications_remote_id(book, source_of(book, record)));
}

static bool is_blocked(const pub_follow_state *follow, const publications_record *record) {
    const pub_follow_action *action = pub_follow_action_for(follow, record->pub_id, record->channel);
    const pub_follow_mark *mark = pub_follow_mark_for(follow, record->pub_id, record->channel);
    if (action != NULL && action->operation == CHANNELS_OP_DELETE) return true;
    return mark != NULL && mark->state != PUB_FOLLOW_MARK_NONE;
}

const publications_record *pub_follow_live_before(const pub_follow_state *follow, const publications_book *book,
                                                  const uint8_t post_id[EDITORIAL_ID_BYTES], pub_follow_before before) {
    const publications_record *best = NULL;
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(book, index);
        if (!is_live_of(record, post_id) || record->channel != before.channel || record->revision >= before.revision) continue;
        if (follow != NULL && is_blocked(follow, record)) continue;
        if (best == NULL || record->revision > best->revision) best = record;
    }
    return best;
}

static void note_withdrawal(const pub_follow_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES], pub_follow_next *next) {
    const posting_book_pub *online = facts->content == NULL ? NULL : posting_book_online(facts->content->pubs, post_id);
    const publications_record *record = online == NULL || facts->pubs == NULL ? NULL : publications_by_id(facts->pubs, online->pub_id);
    if (record == NULL) return;
    next->is_withdrawn = pub_follow_withdrawal_stands(facts->follow, record->pub_id, record->channel) ? 1u : 0u;
    next->withdrawn_for = pub_follow_withdrawn_for(facts->follow, record->pub_id, record->channel);
}

pub_follow_next pub_follow_next_change(const pub_follow_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    const pub_follow_before before = {.revision = UINT32_MAX, .channel = channel};
    const publications_record *live = pub_follow_live_before(facts->follow, facts->pubs, post_id, before);
    pub_follow_next next = {.hold = PUB_FOLLOW_HOLD_CHANNEL};
    note_withdrawal(facts, post_id, &next);
    if (live == NULL) return next;
    next.hold = pub_follow_send_hold(facts->pubs, facts->content, live);
    if (pub_follow_change_hold(facts->pubs, facts->content, live) == PUB_FOLLOW_HOLD_PLACE) {
        next.is_moved = sent_place_stands(&(sent_place_source){.content = facts->content}, live);
    }
    next.typed = pub_follow_typed_number_of(facts->pubs, live);
    if (next.typed.len != 0) return next;
    next.own = message_number_shown(publications_remote_id(facts->pubs, source_of(facts->pubs, live)));
    next.beside = pub_follow_typed_number(facts->follow, facts->pubs, post_id);
    return next;
}

core_str_t pub_follow_typed_number(const pub_follow_state *state, const publications_book *book, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(book, index);
        if (!is_live_of(record, post_id) || pub_follow_mark_for(state, record->pub_id, record->channel) != NULL) continue;
        if (pub_follow_number_is_typed(book, record)) return pub_follow_typed_number_of(book, record);
    }
    return (core_str_t){NULL, 0};
}

static bool is_replaced(const pub_follow_state *state, const publications_record *record) {
    const pub_follow_mark *mark = pub_follow_mark_for(state, record->pub_id, record->channel);
    return mark != NULL && mark->state == PUB_FOLLOW_MARK_SUPERSEDED;
}

const publications_record *pub_follow_number_owner(const pub_follow_state *state, const publications_book *book,
                                                   const publications_record *record, core_str_t number) {
    uint32_t count = publications_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *other = publications_at(book, index);
        if (other == NULL || other->state != EDITORIAL_PUB_LIVE_STATE || is_replaced(state, other)) continue;
        if (message_number_same(publications_remote_id(book, other), number, other->channel == record->channel)) return other;
    }
    return NULL;
}

core_str_t pub_follow_number_before(const publications_book *book, const publications_record *record) {
    const publications_record *best = record_before(book, record);
    return best == NULL ? (core_str_t){NULL, 0} : publications_remote_id(book, best);
}
