#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_gate/src/cases_gate_glue.h"
#include "systems/house/cases/cases_words/cases_words.h"

bool cases_gate_start(cases_gate_run *run, const ev_view *view) {
    run->today = cases_words_today(run->head->time_us);
    run->facts = (cases_gate_facts){.roles = cases_gate_read_roles(view), .book = cases_gate_read_book(view),
                                    .media = cases_gate_read_media(view), .desk = cases_gate_read_desk(view),
                                    .articles = cases_gate_read_articles(view)};
    if (run->facts.articles == NULL) return false;
    return run->facts.roles != NULL && run->facts.book != NULL && run->facts.media != NULL && run->facts.desk != NULL;
}

void cases_gate_as(cases_gate_run *run, uint32_t person) {
    call_ticket ticket = {.person = person, .caller = CALL_CALLER_PERSON};
    run->caller = house_roles_caller(run->facts.roles, &ticket);
    run->caller.door = run->caller.active;
}

void cases_gate_finish(cases_gate_run *run, cases_gate_verdict verdict) {
    run->seen.why = verdict.why;
    run->answer.status = verdict.status;
    (void)cases_gate_emit_media_seen(run->out, &run->seen);
    (void)cases_gate_emit_upload_answer(run->out, &run->answer);
}

uint8_t cases_gate_case_why(const cases_gate_run *run, uint32_t case_id, uint8_t action) {
    const cases_keep_case *found = cases_keep_find(run->facts.book, case_id);
    house_case_facts facts;
    house_case_ask ask = {.action = action, .today = run->today, .target = &facts};
    if (found == NULL) return CASES_WHY_NO_FILE;
    if (found->erased != 0u) return CASES_WHY_ERASED;
    cases_keep_facts(run->facts.book, case_id, &facts);
    return house_access_case(&run->caller, &ask).answer == HOUSE_ALLOWED ? CASES_WHY_ALLOWED : CASES_WHY_NO_ACCESS;
}

uint8_t cases_gate_article_why(const cases_gate_run *run, uint32_t article, uint8_t action) {
    const house_articles_row *found = house_articles_find(run->facts.articles, article);
    house_article_facts facts = {0};
    house_knowhow_ask ask = {.article = &facts, .action = action};
    if (found == NULL) return CASES_WHY_NO_FILE;
    facts.access = found->access;
    return house_access_knowhow(&run->caller, &ask).answer == HOUSE_ALLOWED ? CASES_WHY_ALLOWED : CASES_WHY_NO_ACCESS;
}

uint8_t cases_gate_add_why(const cases_gate_run *run, uint8_t owner_kind, uint32_t owner) {
    if (owner_kind == CASES_OWNER_ARTICLE) return cases_gate_article_why(run, owner, HOUSE_KNOWHOW_ATTACH);
    return owner_kind == CASES_OWNER_CASE ? cases_gate_case_why(run, owner, HOUSE_CASE_MEDIA_ATTACH) : CASES_WHY_NO_ACCESS;
}

uint8_t cases_gate_item_why(const cases_gate_run *run, const cases_media_item *item) {
    house_case_facts facts = {0};
    house_media_facts media = {0};
    house_media_ask ask = {.media = &media, .today = run->today};
    if (item == NULL) return CASES_WHY_NO_FILE;
    if (item->erased != 0u) return CASES_WHY_ERASED;
    if (item->owner_kind == CASES_OWNER_ARTICLE) return cases_gate_article_why(run, item->owner, HOUSE_KNOWHOW_GET);
    if (item->owner_kind != CASES_OWNER_CASE) return CASES_WHY_NO_ACCESS;
    media.scope = item->scope;
    cases_keep_facts(run->facts.book, item->owner, &facts);
    media.scope_case = &facts;
    return house_access_media_get(&run->caller, &ask).answer == HOUSE_ALLOWED ? CASES_WHY_ALLOWED : CASES_WHY_NO_ACCESS;
}

uint8_t cases_gate_file_why(const cases_gate_run *run, uint8_t act, const cases_media_item *item) {
    uint8_t why = cases_gate_item_why(run, item);
    if (act != CASES_MEDIA_ORIGINAL || why != CASES_WHY_ALLOWED) return why;
    if (item->owner_kind != CASES_OWNER_CASE) return CASES_WHY_NO_ACCESS;
    return cases_gate_case_why(run, item->owner, HOUSE_CASE_MEDIA_ORIGINAL);
}
