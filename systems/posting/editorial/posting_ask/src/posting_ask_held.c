#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

static change_held_facts held_facts(const posting_ask_run *run) {
    return (change_held_facts){.alerts = run->facts.alerts, .follow = run->facts.follow, .now_utc = run->now_us < 0 ? 0 : run->now_us / 1000000};
}

static void note(resolve_words_deletion *told, change_held_why why, const publications_record *record) {
    told->held_by = change_held_words(why);
    told->is_paused = why == CHANGE_HELD_PAUSED ? 1u : 0u;
    told->gone_pub_id = record->pub_id;
}

static change_held_why held_why(const posting_ask_run *run, const publications_record *record) {
    const change_held_facts held = held_facts(run);
    if (record->state != EDITORIAL_PUB_LIVE_STATE) return CHANGE_HELD_NOT;
    return change_held_of(&held, record->pub_id, record->channel, EDITORIAL_FOLLOW_OP_DELETE);
}

bool posting_ask_is_held(const posting_ask_run *run, const publications_record *record) {
    return held_why(run, record) != CHANGE_HELD_NOT;
}

bool posting_ask_note_held(const posting_ask_run *run, const publications_record *record, resolve_words_deletion *told) {
    const change_held_why why = held_why(run, record);
    if (why == CHANGE_HELD_NOT) return false;
    note(told, why, record);
    return true;
}

void posting_ask_put_held(const posting_ask_run *run, const publications_record *record, posting_view_buf *buf) {
    resolve_words_deletion told = {0};
    if (posting_ask_note_held(run, record, &told)) resolve_words_put_deletion(buf, &told);
}

static bool will_be_asked(const posting_ask_run *run, const publications_record *record, const posts_entry *entry) {
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    if (record->state != EDITORIAL_PUB_LIVE_STATE || record->remote_id_bytes == 0 || !pub_follow_left_of_post(record, entry)) return false;
    return pub_follow_left_not_asked(&facts, record) && pub_follow_deletion_hold(facts.pubs, facts.content, record) == PUB_FOLLOW_HOLD_NONE;
}

bool posting_ask_tell_held(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words) {
    const change_held_facts held = held_facts(run);
    const uint32_t count = publications_count(run->facts.pubs);
    resolve_words_deletion told = {0};
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(run->facts.pubs, index);
        const change_held_why why = change_held_by_channel(&held, record->channel);
        if (why == CHANGE_HELD_NOT || !will_be_asked(run, record, entry)) continue;
        note(&told, why, record);
    }
    if (told.gone_pub_id == NULL) return false;
    resolve_words_put_deletion(words, &told);
    return true;
}
