#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/pub_follow/pub_follow_left_words.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

typedef struct settle_tally {
    resolve_words_deletion told;
    uint32_t steps;
    uint8_t done[PUB_FOLLOW_STEPS];
} settle_tally;

static bool ask_to_delete_again(const posting_ask_run *run, const publications_record *record) {
    const pub_follow_action *action = pub_follow_action_for(run->facts.follow, record->pub_id, record->channel);
    const editorial_pub_follow_op event = resolve_case_delete_again(action);
    unsigned char *tail = posting_ask_emit_follow_op(run->out, &event, event.remote_id_bytes);
    if (tail == NULL) return false;
    memcpy(tail, action->remote_id, action->remote_id_bytes);
    ev_commit(run->out);
    return true;
}

static bool leave_to_a_person(const posting_ask_run *run, const publications_record *record, uint8_t reason) {
    const posts_entry *entry = posts_find(run->facts.posts, record->post_id);
    const editorial_pub_follow_alert alert = resolve_case_to_a_person(record, entry, reason);
    return posting_ask_emit_follow_alert(run->out, &alert);
}

bool posting_ask_close_on_word(const posting_ask_run *run, const publications_record *record) {
    const editorial_pub_follow_closed closed = resolve_case_closed(record);
    return posting_ask_emit_follow_closed(run->out, &closed);
}

static bool take_step(const posting_ask_run *run, const publications_record *record, uint32_t step) {
    if (step == PUB_FOLLOW_STEP_ASK) return ask_to_delete_again(run, record);
    if (step == PUB_FOLLOW_STEP_MOVED) return leave_to_a_person(run, record, EDITORIAL_FOLLOW_ALERT_PLACE_MOVED);
    if (step == PUB_FOLLOW_STEP_TYPED) return leave_to_a_person(run, record, EDITORIAL_FOLLOW_ALERT_PERSON);
    if (step == PUB_FOLLOW_STEP_LEFT) return leave_to_a_person(run, record, EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE);
    return step == PUB_FOLLOW_STEP_WAITS;
}

static void walk(const posting_ask_run *run, const posts_entry *entry, settle_tally *tally) {
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    const change_held_facts held = posting_ask_held_facts(run);
    uint32_t count = publications_count(run->facts.pubs);
    uint32_t taken = 0;
    for (uint32_t index = 0; index < count && taken < POSTING_ASK_SETTLED_MAX; index++) {
        const publications_record *record = publications_at(run->facts.pubs, index);
        const uint32_t step = pub_follow_step_of(&facts, entry, record);
        if (step == PUB_FOLLOW_STEP_LEAVE || !take_step(run, record, step)) continue;
        if (step == PUB_FOLLOW_STEP_WAITS && !resolve_case_note_held(&held, record, &tally->told)) tally->told.is_running = 1u;
        if (step >= PUB_FOLLOW_STEP_MOVED) pub_follow_left_name(run->facts.pubs, record, &tally->told);
        if (step >= PUB_FOLLOW_STEP_MOVED) tally->told.gone_pub_id = record->pub_id;
        tally->done[step] = 1u;
        taken += 1u;
    }
    tally->steps += taken;
}

uint32_t posting_ask_settle(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words) {
    settle_tally tally = {0};
    walk(run, entry, &tally);
    tally.told.is_asked = tally.done[PUB_FOLLOW_STEP_ASK];
    tally.told.is_moved = tally.done[PUB_FOLLOW_STEP_MOVED];
    tally.told.is_left = tally.done[PUB_FOLLOW_STEP_LEFT];
    tally.told.is_typed = tally.done[PUB_FOLLOW_STEP_TYPED];
    resolve_words_put_deletion(words, &tally.told);
    return tally.steps;
}
