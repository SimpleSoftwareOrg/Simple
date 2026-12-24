#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"
#include "systems/posting/editorial/resolve_words/resolve_words.h"

change_held_facts posting_ask_held_facts(const posting_ask_run *run) {
    return (change_held_facts){.alerts = run->facts.alerts, .follow = run->facts.follow, .channels = run->facts.pubs->channels,
                               .now_utc = run->now_us < 0 ? 0 : run->now_us / 1000000};
}

bool posting_ask_tell_held(const posting_ask_run *run, const posts_entry *entry, posting_view_buf *words) {
    const change_held_facts held = posting_ask_held_facts(run);
    const pub_follow_facts facts = {.follow = run->facts.follow, .pubs = run->facts.pubs, .content = run->facts.content};
    const uint32_t count = publications_count(run->facts.pubs);
    resolve_words_deletion told = {0};
    for (uint32_t index = 0; index < count; index++) {
        const publications_record *record = publications_at(run->facts.pubs, index);
        const change_held_why why = change_held_by_channel(&held, record->channel);
        if (why == CHANGE_HELD_NOT || !pub_follow_left_is_asked(&facts, record, entry)) continue;
        resolve_case_note_why(&told, why, record);
    }
    if (told.gone_pub_id == NULL) return false;
    resolve_words_put_deletion(words, &told);
    return true;
}
