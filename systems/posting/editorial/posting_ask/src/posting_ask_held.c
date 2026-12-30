#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"
#include "systems/posting/editorial/resolve_case/resolve_case.h"

change_held_facts posting_ask_held_facts(const posting_ask_run *run) {
    return (change_held_facts){.alerts = run->facts.alerts, .follow = run->facts.follow, .channels = run->facts.pubs->channels,
                               .now_utc = run->now_us < 0 ? 0 : run->now_us / CORE_MICROS_PER_SECOND};
}

const posting_when_promise *posting_ask_promise_of(const posting_ask_run *run, const goes_out_plan *plan) {
    const goes_out_facts goes = {.content = run->facts.content, .rules = run->facts.rules, .refuses = rules_refuse_text,
                                 .held = posting_ask_held_facts(run), .keys_gone = goes_out_keys_gone(run->facts.alerts)};
    const stands_now_ask ask = {.facts = &goes, .plan = plan, .for_schedule = true, .allow_own_pub = true};
    posting_view_buf room = {.data = run->scratch->note_buf, .cap = sizeof run->scratch->note_buf};
    return stands_now_promise_of(&room, &ask, &run->scratch->when_promise) ? &run->scratch->when_promise : NULL;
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
