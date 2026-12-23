#include <string.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

enum { SETTLE_LEAVE = 0, SETTLE_CLOSE = 1, SETTLE_WAITS = 2, SETTLE_ASK = 3, SETTLE_MOVED = 4, SETTLE_LEFT = 5, SETTLE_STEPS = 6 };

typedef struct settle_tally {
    resolve_words_deletion told;
    uint32_t steps;
    uint8_t done[SETTLE_STEPS];
} settle_tally;

static bool is_live_of_post(const publications_record *record, const posts_entry *entry) {
    return record != NULL && record->state == EDITORIAL_PUB_LIVE_STATE &&
           memcmp(record->post_id, entry->post_id, EDITORIAL_ID_BYTES) == 0;
}

static bool ask_to_delete_again(const posting_ask_run *run, const publications_record *record) {
    const pub_follow_action *action = pub_follow_action_for(run->facts.follow, record->pub_id, record->channel);
    editorial_pub_follow_op event = {.revision = action->revision, .operation = EDITORIAL_FOLLOW_OP_DELETE,
                                     .channel = action->channel, .remote_id_bytes = action->remote_id_bytes};
    unsigned char *tail;
    memcpy(event.pub_id, action->pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.old_pub_id, action->old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.post_id, action->post_id, EDITORIAL_ID_BYTES);
    tail = posting_ask_emit_follow_op(run->out, &event, event.remote_id_bytes);
    if (tail == NULL) return false;
    memcpy(tail, action->remote_id, action->remote_id_bytes);
    ev_commit(run->out);
    return true;
}

static bool leave_to_a_person(const posting_ask_run *run, const publications_record *record, uint8_t reason) {
    const posts_entry *entry = posts_find(run->facts.posts, record->post_id);
    editorial_pub_follow_alert alert = {.revision = record->revision, .channel = record->channel, .reason = reason};
    memcpy(alert.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, record->post_id, EDITORIAL_ID_BYTES);
    if (entry != NULL) memcpy(alert.event_id, entry->event_id, EDITORIAL_ID_BYTES);
    return posting_ask_emit_follow_alert(run->out, &alert);
}

static bool close_on_word(const posting_ask_run *run, const publications_record *record) {
    editorial_pub_follow_closed closed = {.channel = record->channel, .reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN};
    memcpy(closed.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, record->post_id, EDITORIAL_ID_BYTES);
    return posting_ask_emit_follow_closed(run->out, &closed);
}

static bool is_closed(const posts_entry *entry) {
    return entry->state == EDITORIAL_POST_WITHDRAWN_STATE || entry->state == EDITORIAL_POST_REJECTED_STATE;
}

static bool wants_asking(const posting_ask_run *run, const posts_entry *entry, const publications_record *record) {
    if (is_closed(entry)) return pub_follow_may_ask_again(run->facts.follow, record->pub_id, record->channel);
    return pub_follow_deletion_refused(run->facts.follow, record->pub_id, record->channel);
}

static uint32_t step_of_waiting(const posting_ask_run *run, const publications_record *record) {
    const pub_follow_action *action = pub_follow_action_for(run->facts.follow, record->pub_id, record->channel);
    bool can_run = action->status == PUB_FOLLOW_STATUS_IN_FLIGHT ||
                   sent_place_channel_can(run->facts.content, record->channel, EDITORIAL_CHAN_CAN_DELETE);
    return can_run ? SETTLE_WAITS : SETTLE_LEFT;
}

static bool closes_on_word(const posting_ask_run *run, const posts_entry *entry, const publications_record *record) {
    if (entry->state == EDITORIAL_POST_WITHDRAWN_STATE) return true;
    if (is_closed(entry)) {
        return pub_follow_waits_for_a_person(run->facts.follow, record->pub_id, record->channel);
    }
    if (entry->state != EDITORIAL_POST_DRAFT && entry->state != EDITORIAL_POST_STALE_STATE) return false;
    return pub_follow_deletion_lost(run->facts.follow, record->pub_id, record->channel) &&
           pub_follow_open_loss(run->facts.follow, run->facts.pubs, entry->post_id) != NULL;
}

static uint32_t step_of(const posting_ask_run *run, const posts_entry *entry, const publications_record *record) {
    if (pub_follow_deletion_waits(run->facts.follow, record->pub_id, record->channel)) return step_of_waiting(run, record);
    if (wants_asking(run, entry, record) && sent_place_channel_can(run->facts.content, record->channel, EDITORIAL_CHAN_CAN_DELETE)) {
        return sent_place_holds(&(sent_place_source){.content = run->facts.content}, record) ? SETTLE_ASK : SETTLE_MOVED;
    }
    return closes_on_word(run, entry, record) ? SETTLE_CLOSE : SETTLE_LEAVE;
}

static bool take_step(const posting_ask_run *run, const publications_record *record, uint32_t step) {
    if (step == SETTLE_ASK) return ask_to_delete_again(run, record);
    if (step == SETTLE_MOVED) return leave_to_a_person(run, record, EDITORIAL_FOLLOW_ALERT_PLACE_MOVED);
    if (step == SETTLE_LEFT) return leave_to_a_person(run, record, EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE);
    return step == SETTLE_WAITS || close_on_word(run, record);
}

static void name_the_message(const posting_ask_run *run, const publications_record *record, resolve_words_deletion *told) {
    told->number = message_number_shown(publications_remote_id(run->facts.pubs, record));
    told->url = publications_url(run->facts.pubs, record);
}

static void walk(const posting_ask_run *run, const posts_entry *entry, uint32_t first, settle_tally *tally) {
    uint32_t count = publications_count(run->facts.pubs);
    uint32_t taken = 0;
    for (uint32_t index = 0; index < count && taken < POSTING_ASK_SETTLED_MAX; index++) {
        const publications_record *record = publications_at(run->facts.pubs, index);
        uint32_t step = is_live_of_post(record, entry) ? step_of(run, entry, record) : SETTLE_LEAVE;
        if (step < first || !take_step(run, record, step)) continue;
        if (step >= SETTLE_MOVED) name_the_message(run, record, &tally->told);
        tally->done[step] = 1u;
        taken += 1u;
    }
    tally->steps += taken;
}

uint32_t posting_ask_settle(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words) {
    settle_tally tally = {0};
    walk(run, entry, SETTLE_WAITS, &tally);
    if (tally.steps == 0) walk(run, entry, SETTLE_CLOSE, &tally);
    tally.told.is_running = tally.done[SETTLE_WAITS];
    tally.told.is_asked = tally.done[SETTLE_ASK];
    tally.told.is_moved = tally.done[SETTLE_MOVED];
    tally.told.is_left = tally.done[SETTLE_LEFT];
    tally.told.is_closed = tally.done[SETTLE_CLOSE];
    resolve_words_put_deletion(words, &tally.told);
    return tally.steps;
}
