#include <string.h>

#include "lib/mod/relbook/catalog/src/relbook_inner.h"

core_str_t relbook_name(const relbook_row *row) {
    return (core_str_t){row->text, row->name_bytes};
}

core_str_t relbook_plan(const relbook_row *row) {
    return (core_str_t){row->text + row->name_bytes, row->plan_bytes};
}

core_str_t relbook_declaration(const relbook_row *row) {
    return (core_str_t){row->text + row->name_bytes + row->plan_bytes, row->declaration_bytes};
}

static bool number_was_used(const relbook_row *row, const release_agreed *event) {
    for (uint32_t place = 0; place < RELEASE_STEPS_MOST; place++) {
        if (row->agreed_numbers[place] == event->number && row->agreed_what[place] == event->what) return true;
    }
    return false;
}

static relbook_answer yes_waits(const relbook_row *row, const release_agreed *event) {
    bool to_all = relbook_coming(row)->kind == RELPLAN_ALL;
    bool told = row->told_step == event->step;
    if (told && row->told_why == RELEASE_PERSON_UNKNOWN) return RELBOOK_ASKS_NO_YES;
    if (!told && !to_all) return RELBOOK_ASKS_NO_YES;
    if (!to_all || event->what == RELEASE_ACT || event->what == RELEASE_PRESS) return RELBOOK_COUNTS;
    return told && row->told_why == RELEASE_PLAN_SAYS_YES ? RELBOOK_COUNTS : RELBOOK_NEEDS_AN_ACT;
}

static relbook_answer names_enough(const release_agreed *event) {
    if (event->number == 0u) return RELBOOK_WITHOUT_NUMBER;
    return event->person == 0u ? RELBOOK_WITHOUT_PERSON : RELBOOK_COUNTS;
}

relbook_answer relbook_may_agree(const relbook_book *book, const release_agreed *event) {
    uint32_t place = relbook_place(book, event->project, event->release);
    const relbook_row *row = &book->rows[place];
    relbook_answer named = names_enough(event);
    if (place == book->count) return RELBOOK_NO_SUCH_RELEASE;
    if (named != RELBOOK_COUNTS) return named;
    if (relbook_coming(row) == NULL || event->step != row->step + 1u) return RELBOOK_NOT_THIS_STEP;
    if (event->round != row->round) return RELBOOK_ANOTHER_ROUND;
    if (row->agreed_step == event->step) return RELBOOK_AGREED_ALREADY;
    if (number_was_used(row, event)) return RELBOOK_NUMBER_WAS_USED;
    return yes_waits(row, event);
}

bool relbook_runs(const relbook_book *book, uint32_t project, uint64_t release) {
    return relbook_place(book, project, release) < book->count || relbook_live(book, project, release) != NULL;
}

bool relbook_may_stop(const relbook_book *book, const release_stop_asked *event) {
    if (event->from_whom == RELEASE_FROM_PERSON && event->person == 0u) return false;
    return relbook_runs(book, event->project, event->release);
}

uint32_t relbook_differed_left(const relbook_book *book, uint32_t project, uint64_t release) {
    uint32_t place = relbook_place(book, project, release);
    if (place == book->count || book->rows[place].differed >= RELEASE_DIFFERED_MOST) return 0;
    return RELEASE_DIFFERED_MOST - book->rows[place].differed;
}

uint8_t relbook_reach(const relbook_row *row) {
    const relbook_step *next = relbook_coming(row);
    if (next == NULL || next->kind == RELPLAN_SHADOW || next->kind == RELPLAN_COPY) return RELEASE_REACH_NOBODY;
    if (next->kind == RELPLAN_PERSON) return RELEASE_REACH_ONE;
    return next->kind == RELPLAN_SHARE ? RELEASE_REACH_SHARE : RELEASE_REACH_ALL;
}

uint64_t relbook_not_seen(const relbook_row *row) {
    return row->due & ~row->shown;
}

static void share_of_row(relroute_share *share, const relbook_row *row) {
    if (row->stage < RELEASE_ONE_PERSON) return;
    share->always = row->customer;
    share->value = row->value;
    share->property = row->property;
    share->parts = row->parts;
    share->all = row->stage >= RELEASE_TO_ALL;
}

bool relbook_share(const relbook_book *book, uint32_t project, core_str_t system, relbook_service *service) {
    uint32_t place = system.len == 0u ? RELBOOK_SYSTEMS : relbook_system_at(book, project, system);
    const relbook_pair *pair = place < RELBOOK_SYSTEMS ? &book->systems[place].now : NULL;
    uint32_t running;
    memset(service, 0, sizeof *service);
    if (pair == NULL || pair->release == 0u) return false;
    service->old_digest = pair->old_digest;
    service->new_digest = pair->new_digest;
    service->share.release = pair->release;
    service->share.all = pair->live != 0u;
    running = relbook_running(book, place);
    if (running < book->count) share_of_row(&service->share, &book->rows[running]);
    return true;
}

static bool is_new_for(const relbook_row *row, uint64_t customer) {
    return customer != 0u && row->customer == customer && (row->stage == RELEASE_ONE_PERSON || row->stage == RELEASE_A_SHARE);
}

static void fill_paper(relbook_new *entry, const reldecl *paper) {
    const reldecl_row *says = reldecl_next(paper, RELDECL_SAYS, NULL);
    const reldecl_row *place = reldecl_next(paper, RELDECL_PLACE, NULL);
    if (says != NULL) entry->says = says->text;
    for (; place != NULL && entry->place_count < RELDECL_PLACES; place = reldecl_next(paper, RELDECL_PLACE, place)) {
        entry->places[entry->place_count] = place->name;
        entry->place_count++;
    }
}

uint32_t relbook_for(const relbook_book *book, const relbook_asker *asker, relbook_new *list, uint32_t room) {
    uint32_t found = 0;
    for (uint32_t place = 0; place < book->count && found < room; place++) {
        const relbook_row *row = &book->rows[place];
        reldecl_refusal why;
        if (!is_new_for(row, asker->customer)) continue;
        list[found] = (relbook_new){.release = row->release, .digest = row->new_digest, .mark = row->mark, .commit = row->commit,
                                    .project = row->project, .round = row->round, .system = relbook_name(row),
                                    .not_seen = relbook_not_seen(row), .reach = relbook_reach(row), .stage = row->stage};
        if (reldecl_read(relbook_declaration(row), asker->paper, &why)) fill_paper(&list[found], asker->paper);
        found++;
    }
    return found;
}
