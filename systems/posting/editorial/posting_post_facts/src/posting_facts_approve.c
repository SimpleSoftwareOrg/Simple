#include <string.h>

#include "systems/posting/editorial/posting_post_facts/posting_post_facts.h"

void posting_approve_reset(posting_approve_ask *ask) {
    if (ask == NULL) return;
    memset(ask->marks, 0, sizeof ask->marks);
    ask->asked_count = 0u;
}

static bool posting_facts_books_ready(const posting_view_facts *facts) {
    if (facts->pubs == NULL || facts->drafting == NULL || facts->rules == NULL) return false;
    return facts->content != NULL && facts->follow != NULL && facts->marks != NULL;
}

static uint8_t posting_facts_verdict_of(uint8_t mark) {
    if (mark == POSTING_APPROVE_TAKES || mark == POSTING_APPROVE_REFUSES) return mark;
    return POSTING_APPROVE_NOT_ASKED;
}

static uint8_t posting_facts_ask_one(const posting_view_facts *facts, const posts_entry *entry) {
    posting_ask_facts asked = {.posts = facts->posts, .pubs = facts->pubs, .drafting = facts->drafting,
                               .rules = facts->rules, .content = facts->content, .schedule = facts->schedule,
                               .week_batch = facts->week_batch, .follow = facts->follow, .marks = facts->marks,
                               .alerts = facts->alerts};
    if (!posting_facts_books_ready(facts)) return POSTING_APPROVE_NOT_ASKED;
    facts->approve_ask->asked_count += 1u;
    return posting_ask_refuses(&asked, &facts->approve_ask->room, entry)
               ? POSTING_APPROVE_REFUSES : POSTING_APPROVE_TAKES;
}

uint8_t posting_facts_may_approve(const posting_view_facts *facts, const posts_entry *entry) {
    size_t slot;
    uint8_t verdict;
    if (facts == NULL || facts->posts == NULL || entry == NULL || facts->approve_ask == NULL) {
        return POSTING_APPROVE_NOT_ASKED;
    }
    slot = (size_t)(entry - facts->posts->entries);
    if (slot >= POSTS_CAP) return POSTING_APPROVE_NOT_ASKED;
    verdict = posting_facts_verdict_of(facts->approve_ask->marks[slot]);
    if (verdict != POSTING_APPROVE_NOT_ASKED) return verdict;
    verdict = posting_facts_ask_one(facts, entry);
    facts->approve_ask->marks[slot] = verdict;
    return verdict;
}
