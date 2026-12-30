#include "lib/sim/itemsim/src/itemsim_internal.h"

#include <string.h>

#include "lib/base/core/units.h"

enum { INVENTED_PAPER_BYTES = 32, CHOICES_OFFERED = 2 };

static const char GRANT_WORDS[] = "rule";

static askbook_key make_ask_key(uint64_t seq) {
    return (askbook_key){.seq = seq, .cluster = 1, .epoch = 1};
}

static askbook_paper make_paper(uint64_t value) {
    askbook_paper paper;
    memset(&paper, 0, sizeof paper);
    paper.length = value == 0 ? 0u : INVENTED_PAPER_BYTES;
    memcpy(paper.hash, &value, sizeof value);
    return paper;
}

static void fill_ask_kind_defaults(askbook_question *question, const itemsim_fact *fact) {
    if (question->kind == ASKBOOK_CHOOSE) {
        question->choices = CHOICES_OFFERED;
        question->recommended = 1;
    }
    if (question->kind == ASKBOOK_LIVE_ONLY_FOR_YOU || question->kind == ASKBOOK_APPROVE) {
        question->place = fact->flag_second ? ASKBOOK_ON_A_COPY : ASKBOOK_LIVE;
        question->reach = ASKBOOK_ONE_PERSON;
    }
}

static void fill_ask_question(askbook_question *question, const itemsim_fact *fact) {
    question->ask = make_ask_key(fact->ask);
    question->item = make_ask_key(fact->item);
    question->asker = fact->extra == 0 ? 1u : fact->extra;
    question->project = 1;
    question->person = fact->person == 0 ? ITEMSIM_PERSON_ASKER : fact->person;
    question->kind = fact->ask_kind;
    question->undo = fact->flag_first ? ASKBOOK_CAN_BE_UNDONE : ASKBOOK_LASTS;
    question->paper = make_paper(fact->paper);
    if (fact->value != 0) question->minutes = fact->value;
    else question->minutes = question->undo == ASKBOOK_CAN_BE_UNDONE ? ITEMSIM_DAY_MINUTES : 0u;
    fill_ask_kind_defaults(question, fact);
}

static bool is_approval_kind(askbook_kind kind) {
    return kind == ASKBOOK_LIVE_ONLY_FOR_YOU || kind == ASKBOOK_APPROVE;
}

static bool is_person_answer(itemsim_fact_kind kind) {
    return kind == ITEMSIM_FACT_ASK_ANSWERED || kind == ITEMSIM_FACT_ASK_OVERRULED;
}

static bool is_ask_cleared(itemsim_fact_kind kind) {
    return kind == ITEMSIM_FACT_ASK_TAKEN_BACK || kind == ITEMSIM_FACT_ASK_WITHDRAWN;
}

bool itemsim_has_person_approval(const itemsim_state *state, uint64_t item) {
    const itemsim_item_meta *meta = itemsim_meta_find(state, item);
    askbook_key ask_key;
    const askbook_ask *ask;
    if (meta == 0 || !meta->person_approved || meta->approved_ask == 0) return false;
    ask_key = make_ask_key(meta->approved_ask);
    ask = askbook_find(&state->asks, &ask_key);
    if (ask == 0 || ask->question.item.seq != item) return false;
    return is_approval_kind(ask->question.kind) && ask->settled.how == ASKBOOK_BY_PERSON &&
           ask->settled.answer == ASKBOOK_YES;
}

bool itemsim_may_reach_others(const itemsim_state *state, const itemsim_item_meta *meta) {
    return (meta->live_for_one || meta->on_copy) && itemsim_has_person_approval(state, meta->item);
}

static bool is_current_ask(const itemsim_item_meta *meta, askbook_kind kind, uint64_t ask) {
    if (is_approval_kind(kind)) return meta->approval_ask == ask;
    if (kind == ASKBOOK_CONFIRM_EXAMPLES) return meta->examples_ask == ask;
    if (kind == ASKBOOK_LOOK_AT_MOCKUPS) return meta->mockups_ask == ask;
    return kind != ASKBOOK_START_THIS || meta->start_ask == ask;
}

bool itemsim_has_open_ask(const itemsim_state *state, const itemsim_item_meta *meta) {
    for (uint32_t index = 0; index < state->asks.count; index++) {
        const askbook_ask *ask = &state->asks.asks[index];
        if (ask->question.item.seq != meta->item || ask->settled.how != ASKBOOK_STANDS_OPEN) continue;
        if (is_current_ask(meta, ask->question.kind, ask->question.ask.seq)) return true;
    }
    return false;
}

bool itemsim_waits_for_yes(const itemsim_state *state, const itemsim_item_meta *meta) {
    while (meta != 0) {
        if (meta->needs_yes && !meta->owner_said_yes) return true;
        meta = itemsim_meta_find(state, meta->parent);
    }
    return false;
}

static void note_mockups_asked(itemsim_item_meta *meta, uint32_t minute) {
    meta->mockups_asked = true;
    meta->mockups_asked_minute = minute;
    meta->mockups_looked = false;
    meta->mockups_nobody_looked = false;
}

static void note_examples_asked(itemsim_item_meta *meta, const askbook_ask *ask) {
    meta->examples_ask = ask->question.ask.seq;
    meta->examples_confirmed = false;
    meta->examples_silent = ask->settled.how != ASKBOOK_STANDS_OPEN;
    if (meta->examples_count == 0) meta->examples_count = 1u;
    meta->example_results = 0;
    itemsim_forget_approval(meta);
}

static void note_ask_opened(itemsim_item_meta *meta, const askbook_ask *ask, uint32_t minute) {
    askbook_kind kind = ask->question.kind;
    meta->open_ask_minute = minute;
    if (is_approval_kind(kind)) {
        itemsim_forget_approval(meta);
        meta->approval_ask = ask->question.ask.seq;
    }
    if (kind == ASKBOOK_CONFIRM_EXAMPLES) note_examples_asked(meta, ask);
    if (kind == ASKBOOK_LOOK_AT_MOCKUPS) {
        meta->mockups_ask = ask->question.ask.seq;
        note_mockups_asked(meta, minute);
    }
    if (kind == ASKBOOK_START_THIS) {
        meta->start_ask = ask->question.ask.seq;
        meta->owner_said_yes = false;
    }
}

static itemsim_error fold_ask_wanted(itemsim_state *state, const itemsim_fact *fact) {
    const itemsim_item_meta *meta = itemsim_meta_find(state, fact->item);
    if (meta == 0 || !meta->open) return ITEMSIM_E_CLOSED_CHANGED;
    if (fact->ask_kind == ASKBOOK_NO_KIND) return ITEMSIM_E_ASK_REFUSED;
    return ITEMSIM_OK;
}

static itemsim_error check_approval_asked(const itemsim_item_meta *meta, const itemsim_fact *fact) {
    if (meta->live_others) return ITEMSIM_E_ASK_REFUSED;
    if (fact->flag_second != meta->on_copy) return ITEMSIM_E_BAD_FACT;
    if (fact->ask_kind == ASKBOOK_APPROVE) return ITEMSIM_OK;
    return meta->live_for_one || meta->on_copy ? ITEMSIM_OK : ITEMSIM_E_BAD_FACT;
}

static itemsim_error check_ask_opened(const itemsim_item_meta *meta, const itemsim_fact *fact) {
    if (meta == 0 || !meta->open) return ITEMSIM_E_CLOSED_CHANGED;
    if (fact->ask_kind == ASKBOOK_CONFIRM_EXAMPLES) return itemsim_is_shown(meta) ? ITEMSIM_E_APPROVAL_MISSING_EX : ITEMSIM_OK;
    return is_approval_kind(fact->ask_kind) ? check_approval_asked(meta, fact) : ITEMSIM_OK;
}

static itemsim_error fold_ask_opened(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    itemsim_item_meta *meta = itemsim_meta_find_mut(state, fact->item);
    askbook_fact *entry = &scratch->ask_scratch;
    itemsim_error err = check_ask_opened(meta, fact);
    if (err != ITEMSIM_OK) return err;
    memset(entry, 0, sizeof *entry);
    entry->kind = ASKBOOK_ASKED;
    entry->time_s = (uint64_t)state->minute * CORE_SECONDS_PER_MINUTE;
    fill_ask_question(&entry->question, fact);
    if (askbook_apply(&state->asks, entry) != ASKBOOK_APPLIED) return ITEMSIM_E_ASK_REFUSED;
    state->questions = state->questions + 1u;
    note_ask_opened(meta, askbook_find(&state->asks, &entry->question.ask), state->minute);
    return ITEMSIM_OK;
}

static askbook_fact_kind map_ask_fact(itemsim_fact_kind kind) {
    if (kind == ITEMSIM_FACT_ASK_ANSWERED) return ASKBOOK_ANSWERED;
    if (kind == ITEMSIM_FACT_ASK_OVERRULED) return ASKBOOK_OVERRULED;
    if (kind == ITEMSIM_FACT_ASK_REPLIED) return ASKBOOK_REPLIED;
    if (kind == ITEMSIM_FACT_ASK_SETTLED) return ASKBOOK_SILENT;
    if (kind == ITEMSIM_FACT_ASK_DECIDED) return ASKBOOK_DECIDED;
    if (kind == ITEMSIM_FACT_ASK_TAKEN_BACK) return ASKBOOK_TAKEN_BACK;
    if (kind == ITEMSIM_FACT_ASK_WITHDRAWN) return ASKBOOK_WITHDRAWN;
    return ASKBOOK_NO_FACT;
}

static void note_examples_outcome(itemsim_item_meta *meta, const itemsim_fact *fact) {
    if (is_person_answer(fact->kind) && fact->ask_answer == ASKBOOK_YES) {
        meta->examples_confirmed = true;
        meta->examples_silent = false;
    } else if (fact->kind == ITEMSIM_FACT_ASK_SETTLED || fact->kind == ITEMSIM_FACT_ASK_DECIDED) {
        meta->examples_silent = true;
    } else if ((is_person_answer(fact->kind) && fact->ask_answer == ASKBOOK_SEND_BACK) || is_ask_cleared(fact->kind)) {
        meta->examples_confirmed = false;
        meta->examples_silent = false;
    }
}

static bool starts_anew(const itemsim_fact *fact) {
    if (fact->kind == ITEMSIM_FACT_ASK_REPLIED || fact->kind == ITEMSIM_FACT_ASK_TAKEN_BACK) return true;
    return is_person_answer(fact->kind) && (fact->ask_answer == ASKBOOK_LATER || fact->ask_answer == ASKBOOK_QUESTION_BACK);
}

static void note_mockups_outcome(itemsim_item_meta *meta, const itemsim_fact *fact, uint32_t minute) {
    if (starts_anew(fact)) {
        note_mockups_asked(meta, minute);
    } else if (is_person_answer(fact->kind) && fact->ask_answer == ASKBOOK_YES) {
        meta->mockups_looked = true;
        meta->mockups_nobody_looked = false;
    } else if (fact->kind == ITEMSIM_FACT_ASK_SETTLED) {
        meta->mockups_nobody_looked = true;
    } else if (is_person_answer(fact->kind) || fact->kind == ITEMSIM_FACT_ASK_WITHDRAWN) {
        meta->mockups_looked = false;
        meta->mockups_nobody_looked = false;
        meta->mockups_asked = false;
    }
}

static void note_approval_outcome(itemsim_item_meta *meta, const askbook_ask *settled, const itemsim_fact *fact) {
    if (settled->settled.how == ASKBOOK_BY_PERSON && settled->settled.answer == ASKBOOK_YES) {
        meta->person_approved = true;
        meta->approved_ask = fact->ask;
        return;
    }
    if (is_ask_cleared(fact->kind) || (is_person_answer(fact->kind) && fact->ask_answer == ASKBOOK_SEND_BACK)) {
        meta->person_approved = false;
        meta->approved_ask = 0;
    }
}

static void note_owner_word(itemsim_item_meta *meta, const askbook_ask *ask) {
    bool by_owner = ask->settled.how == ASKBOOK_BY_PERSON && ask->settled.person == ITEMSIM_PERSON_OWNER;
    if (ask->question.kind == ASKBOOK_START_THIS) meta->owner_said_yes = by_owner && ask->settled.answer == ASKBOOK_YES;
    if (ask->question.kind == ASKBOOK_CHOOSE && by_owner) meta->waits_for_owner = false;
}

static void note_ask_outcome(itemsim_state *state, itemsim_item_meta *meta, const askbook_ask *ask, const itemsim_fact *fact) {
    if (fact->kind == ITEMSIM_FACT_ASK_DECIDED) state->decisions_seen = state->decisions_seen + 1u;
    if (fact->kind == ITEMSIM_FACT_ASK_TAKEN_BACK) state->takebacks_seen = state->takebacks_seen + 1u;
    if (meta == 0 || ask == 0 || !is_current_ask(meta, ask->question.kind, fact->ask)) return;
    if (fact->kind == ITEMSIM_FACT_ASK_TAKEN_BACK) meta->taken_back = true;
    if (ask->question.kind == ASKBOOK_CONFIRM_EXAMPLES) note_examples_outcome(meta, fact);
    if (ask->question.kind == ASKBOOK_LOOK_AT_MOCKUPS) note_mockups_outcome(meta, fact, state->minute);
    if (is_approval_kind(ask->question.kind)) note_approval_outcome(meta, ask, fact);
    note_owner_word(meta, ask);
}

static bool step_after_is_open(const itemsim_item_meta *meta, const askbook_ask *ask, const itemsim_fact *fact) {
    if (meta != 0 && ask != 0 && is_approval_kind(ask->question.kind) && meta->live_others) return false;
    return fact->flag_third;
}

static void fill_ask_settle(askbook_fact *entry, const askbook_ask *open_ask, const itemsim_fact *fact, uint32_t minute) {
    memset(entry, 0, sizeof *entry);
    entry->kind = map_ask_fact(fact->kind);
    entry->time_s = (uint64_t)minute * CORE_SECONDS_PER_MINUTE;
    entry->ask = make_ask_key(fact->ask);
    entry->person = fact->person == 0 ? ITEMSIM_PERSON_ASKER : fact->person;
    entry->owner = fact->flag_first;
    entry->team = fact->flag_second;
    entry->answer = fact->ask_answer;
    entry->choice = fact->value;
    entry->asker = fact->extra == 0 ? 1u : fact->extra;
    if (open_ask != 0) entry->question.paper = open_ask->question.paper;
    entry->paper = make_paper(fact->paper);
    if (is_person_answer(fact->kind) && fact->paper != 0) entry->question.paper = entry->paper;
    memcpy(entry->seen, entry->question.paper.hash, ASKBOOK_HASH_BYTES);
}

static uint32_t elapsed_since_ask(const itemsim_item_meta *meta, uint32_t minute) {
    return (meta != 0 && minute >= meta->open_ask_minute) ? minute - meta->open_ask_minute : 0u;
}

static itemsim_error check_ask_settle(const itemsim_state *state, const itemsim_item_meta *meta,
                                      const askbook_ask *open_ask, const itemsim_fact *fact) {
    if (open_ask == 0) return ITEMSIM_OK;
    if (fact->kind != ITEMSIM_FACT_ASK_SETTLED || !state->enforce_approval_wait) return ITEMSIM_OK;
    return itemsim_approval_waits(open_ask->question.kind, elapsed_since_ask(meta, state->minute)) ? ITEMSIM_E_SILENT_PUBLIC : ITEMSIM_OK;
}

static itemsim_error resolve_ask_item(itemsim_state *state, const askbook_ask *open_ask,
                                      uint64_t fact_item, itemsim_item_meta **out) {
    uint64_t item_id = open_ask != 0 ? open_ask->question.item.seq : fact_item;
    itemsim_item_meta *meta;
    if (open_ask != 0 && fact_item != 0 && fact_item != open_ask->question.item.seq) return ITEMSIM_E_BAD_FACT;
    if (item_id == 0) {
        *out = 0;
        return ITEMSIM_OK;
    }
    meta = itemsim_meta_find_mut(state, item_id);
    if (meta == 0 || !meta->open) return ITEMSIM_E_CLOSED_CHANGED;
    *out = meta;
    return ITEMSIM_OK;
}

static itemsim_error fold_ask_settle(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    askbook_key ask_key = make_ask_key(fact->ask);
    const askbook_ask *open_ask = askbook_find(&state->asks, &ask_key);
    itemsim_item_meta *meta = 0;
    itemsim_error err;
    if (map_ask_fact(fact->kind) == ASKBOOK_NO_FACT) return ITEMSIM_E_BAD_FACT;
    err = resolve_ask_item(state, open_ask, fact->item, &meta);
    if (err == ITEMSIM_OK) err = check_ask_settle(state, meta, open_ask, fact);
    if (err != ITEMSIM_OK) return err;
    fill_ask_settle(&scratch->ask_scratch, open_ask, fact, state->minute);
    scratch->ask_scratch.step_open = step_after_is_open(meta, open_ask, fact);
    if (askbook_apply(&state->asks, &scratch->ask_scratch) != ASKBOOK_APPLIED) return ITEMSIM_E_ASK_REFUSED;
    note_ask_outcome(state, meta, askbook_find(&state->asks, &ask_key), fact);
    return ITEMSIM_OK;
}

static uint32_t grant_person(const itemsim_fact *fact) {
    return fact->person == 0 ? ITEMSIM_PERSON_OWNER : fact->person;
}

static void fill_grant(askbook_giving *giving, const itemsim_fact *fact, uint32_t minute) {
    memset(giving, 0, sizeof *giving);
    giving->owner = grant_person(fact) == ITEMSIM_PERSON_OWNER;
    giving->time_s = (uint64_t)minute * CORE_SECONDS_PER_MINUTE;
    giving->grant.number = fact->grant;
    giving->grant.act = fact->grant;
    giving->grant.person = grant_person(fact);
    giving->grant.project = 1;
    giving->grant.kind = fact->ask_kind;
    giving->grant.over = ASKBOOK_ONE_PROJECT;
    giving->grant.until_s = giving->time_s + (uint64_t)fact->value * CORE_SECONDS_PER_MINUTE;
    giving->grant.times = fact->extra == 0 ? 1u : fact->extra;
    giving->grant.words_length = sizeof GRANT_WORDS - 1u;
    memcpy(giving->grant.words, GRANT_WORDS, sizeof GRANT_WORDS - 1u);
}

static itemsim_error fold_grant(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    if (fact->item != 0) {
        const itemsim_item_meta *meta = itemsim_meta_find(state, fact->item);
        if (meta == 0 || !meta->open) return ITEMSIM_E_CLOSED_CHANGED;
    }
    if (fact->kind == ITEMSIM_FACT_ASK_GRANT_GIVEN) {
        fill_grant(&scratch->giving_scratch, fact, state->minute);
        return askbook_give(&state->asks, &scratch->giving_scratch) == ASKBOOK_APPLIED ? ITEMSIM_OK : ITEMSIM_E_ASK_REFUSED;
    }
    askbook_grant_back back = {
        .number = fact->grant, .time_s = (uint64_t)state->minute * CORE_SECONDS_PER_MINUTE, .person = grant_person(fact),
        .owner = grant_person(fact) == ITEMSIM_PERSON_OWNER};
    return askbook_take_grant_back(&state->asks, &back) == ASKBOOK_APPLIED ? ITEMSIM_OK : ITEMSIM_E_ASK_REFUSED;
}

itemsim_error itemsim_fold_ask_group(itemsim_state *state, const itemsim_fact *fact, itemsim_runner *scratch) {
    if (fact->kind == ITEMSIM_FACT_ASK_WANTED) return fold_ask_wanted(state, fact);
    if (fact->kind == ITEMSIM_FACT_ASK_OPENED) return fold_ask_opened(state, fact, scratch);
    if (fact->kind == ITEMSIM_FACT_ASK_GRANT_GIVEN || fact->kind == ITEMSIM_FACT_ASK_GRANT_ENDED) {
        return fold_grant(state, fact, scratch);
    }
    if (map_ask_fact(fact->kind) != ASKBOOK_NO_FACT) return fold_ask_settle(state, fact, scratch);
    return ITEMSIM_E_BAD_FACT;
}
