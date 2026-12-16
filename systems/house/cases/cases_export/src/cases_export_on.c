#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_export/src/cases_export_glue.h"

typedef bool (*export_ends_fn)(const cases_export_facts *facts, const cases_export_row *row, const void *event);

static bool read_facts(const ev_view *view, cases_export_facts *facts) {
    *facts = (cases_export_facts){.roles = cases_export_read_roles(view), .book = cases_export_read_book(view),
                                  .exports = cases_export_read_exports(view)};
    return facts->roles != NULL && facts->book != NULL && facts->exports != NULL;
}

house_caller cases_export_person(const house_roles_book *roles, uint32_t person) {
    call_ticket ticket = {.person = person, .caller = CALL_CALLER_PERSON};
    house_caller caller = house_roles_caller(roles, &ticket);
    caller.door = caller.active;
    return caller;
}

static bool may_hold(const cases_export_facts *facts, const cases_export_row *row) {
    const cases_keep_case *found = cases_keep_find(facts->book, row->case_id);
    house_caller owner = cases_export_person(facts->roles, row->editor);
    house_case_facts target = {0};
    house_case_ask ask = {.action = HOUSE_CASE_EXPORT, .target = &target};
    if (found == NULL || found->erased != 0u) return false;
    cases_keep_facts(facts->book, row->case_id, &target);
    return house_access_case(&owner, &ask).answer == HOUSE_ALLOWED;
}

bool cases_export_let_go(ev_out *out, uint64_t starts, const uint8_t hash[CASES_HASH_BYTES]) {
    export_drop event = {.starts = starts};
    memcpy(event.hash, hash, sizeof event.hash);
    return cases_export_emit_drop(out, &event);
}

static void drop_where(const cases_export_facts *facts, ev_out *out, export_ends_fn ends, const void *event) {
    for (uint32_t index = 0; index < CASES_EXPORT_ROWS; index++) {
        const cases_export_row *row = &facts->exports->rows[index];
        if (row->phase != CASES_EXPORT_READY || !ends(facts, row, event)) continue;
        (void)cases_export_let_go(out, facts->exports->starts, row->hash);
    }
}

void cases_export_on_written(const ev_view *view, const ev_head *head, const export_written *event, ev_out *out) {
    cases_export_facts facts;
    const cases_export_row *row = NULL;
    cases_exported record = {.bytes = event->bytes};
    (void)head;
    if (event->outcome != EXPORT_OK || !read_facts(view, &facts) || event->starts != facts.exports->starts) return;
    row = cases_export_of_stream(facts.exports, event->stream);
    if (row == NULL || row->stream < facts.exports->erased_seq || !may_hold(&facts, row)) {
        (void)cases_export_let_go(out, facts.exports->starts, event->hash);
        return;
    }
    record.case_id = row->case_id;
    record.editor = row->editor;
    memcpy(record.hash, event->hash, sizeof record.hash);
    (void)cases_export_emit_exported(out, &record);
}

static bool lost(const cases_export_facts *facts, const cases_export_row *row, const void *event) {
    const cases_keep_case *found = cases_keep_find(facts->book, row->case_id);
    (void)event;
    return (found == NULL || found->erased == 0u) && !may_hold(facts, row);
}

void cases_export_on_rights_changed(const ev_view *view, const ev_head *head, const cases_rights_changed *event, ev_out *out) {
    cases_export_facts facts;
    (void)head;
    if (read_facts(view, &facts)) drop_where(&facts, out, lost, event);
}

static bool erased_with(const cases_export_facts *facts, const cases_export_row *row, const void *event) {
    const cases_erased *erased = event;
    (void)facts;
    return erased->target_kind == CASES_TARGET_PROFILE || erased->target == row->case_id;
}

void cases_export_on_erased(const ev_view *view, const ev_head *head, const cases_erased *event, ev_out *out) {
    cases_export_facts facts;
    (void)head;
    if (read_facts(view, &facts)) drop_where(&facts, out, erased_with, event);
}

static bool old(const cases_export_facts *facts, const cases_export_row *row, const void *event) {
    const ev_head *head = event;
    (void)facts;
    return !cases_export_ready(row, head->time_us);
}

void cases_export_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    cases_export_facts facts;
    (void)event;
    if (read_facts(view, &facts)) drop_where(&facts, out, old, head);
}
