#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/pub_follow/pub_follow_left_words.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

typedef struct settle_tally {
    resolve_words_deletion told;
    uint32_t steps;
    uint8_t done[PUB_FOLLOW_STEPS];
    bool skips_closed;
} settle_tally;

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

bool posting_ask_leave_to_person(const posting_ask_run *run, const publications_record *record, uint8_t reason) {
    const posts_entry *entry = posts_find(run->facts.posts, record->post_id);
    editorial_pub_follow_alert alert = {.revision = record->revision, .channel = record->channel, .reason = reason};
    memcpy(alert.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, record->post_id, EDITORIAL_ID_BYTES);
    if (entry != NULL) memcpy(alert.event_id, entry->event_id, EDITORIAL_ID_BYTES);
    return posting_ask_emit_follow_alert(run->out, &alert);
}

bool posting_ask_close(const posting_ask_run *run, const publications_record *record, uint8_t reason) {
    editorial_pub_follow_closed closed = {.channel = record->channel, .reason = reason};
    memcpy(closed.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, record->post_id, EDITORIAL_ID_BYTES);
    return posting_ask_emit_follow_closed(run->out, &closed);
}

bool posting_ask_close_on_word(const posting_ask_run *run, const publications_record *record) {
    return posting_ask_close(run, record, record->is_number_found != 0 ? EDITORIAL_FOLLOW_CLOSED_NOT_THIS : EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
}

static bool take_step(const posting_ask_run *run, const publications_record *record, uint32_t step) {
    if (step == PUB_FOLLOW_STEP_ASK) return ask_to_delete_again(run, record);
    if (step == PUB_FOLLOW_STEP_MOVED) return posting_ask_leave_to_person(run, record, EDITORIAL_FOLLOW_ALERT_PLACE_MOVED);
    if (step == PUB_FOLLOW_STEP_TYPED) return posting_ask_leave_to_person(run, record, EDITORIAL_FOLLOW_ALERT_PERSON);
    if (step == PUB_FOLLOW_STEP_LEFT) return posting_ask_leave_to_person(run, record, EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE);
    return step == PUB_FOLLOW_STEP_WAITS || posting_ask_close_on_word(run, record);
}

static void walk(const posting_ask_run *run, const posts_entry *entry, uint32_t first, settle_tally *tally) {
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    uint32_t count = publications_count(run->facts.pubs);
    uint32_t taken = 0;
    for (uint32_t index = 0; index < count && taken < POSTING_ASK_SETTLED_MAX; index++) {
        const publications_record *record = publications_at(run->facts.pubs, index);
        uint32_t step = tally->skips_closed ? pub_follow_step_anew(&facts, entry, record) : pub_follow_step_of(&facts, entry, record);
        if (step < first || !take_step(run, record, step)) continue;
        if (step >= PUB_FOLLOW_STEP_MOVED) pub_follow_left_name(run->facts.pubs, record, &tally->told);
        tally->done[step] = 1u;
        taken += 1u;
    }
    tally->steps += taken;
}

uint32_t posting_ask_settle(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words) {
    settle_tally tally = {.skips_closed = true};
    walk(run, entry, PUB_FOLLOW_STEP_WAITS, &tally);
    if (tally.steps == 0) walk(run, entry, PUB_FOLLOW_STEP_CLOSE, &tally);
    tally.skips_closed = false;
    if (tally.steps == 0) walk(run, entry, PUB_FOLLOW_STEP_CLOSE, &tally);
    tally.told.is_running = tally.done[PUB_FOLLOW_STEP_WAITS];
    tally.told.is_asked = tally.done[PUB_FOLLOW_STEP_ASK];
    tally.told.is_moved = tally.done[PUB_FOLLOW_STEP_MOVED];
    tally.told.is_left = tally.done[PUB_FOLLOW_STEP_LEFT];
    tally.told.is_typed = tally.done[PUB_FOLLOW_STEP_TYPED];
    tally.told.is_closed = tally.done[PUB_FOLLOW_STEP_CLOSE];
    resolve_words_put_deletion(words, &tally.told);
    return tally.steps;
}
