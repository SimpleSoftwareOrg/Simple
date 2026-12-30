#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/relbook/src/relbook_inner.h"

_Static_assert(RELPLAN_FILE == RELEASE_AS_FILE && RELPLAN_SWITCH == RELEASE_AS_SWITCH, "the ways are those of the plan");
_Static_assert(RELPLAN_STEPS == RELEASE_STEPS_MOST && RELPLAN_BYTES == RELEASE_PLAN_MOST, "a plan fits into an order");
_Static_assert(RELDECL_BYTES == RELEASE_DECLARATION_MOST, "a declaration fits into an order");

static bool refuse(release_ended *refused, uint8_t reason) {
    refused->result = RELEASE_REFUSED;
    refused->reason = reason;
    return false;
}

static bool refuse_plan(release_ended *refused, const relplan_refusal *why) {
    refused->line = why->line;
    refused->reasons_of = RELEASE_REASON_PLAN;
    return refuse(refused, why->reason & UINT8_MAX);
}

static bool refuse_declaration(release_ended *refused, const reldecl_refusal *why) {
    refused->line = why->line;
    refused->reasons_of = RELEASE_REASON_DECLARATION;
    return refuse(refused, why->reason & UINT8_MAX);
}

uint32_t relbook_property(const relbook_table *table, core_str_t name) {
    for (uint32_t place = 0; place < table->properties.count; place++) {
        if (core_str_eq(table->properties.names[place], name)) return place;
    }
    return RELEASE_PROPERTY_LAST + 1;
}

static bool properties_known(const relplan *plan, const relbook_table *table, release_ended *refused) {
    for (uint32_t place = 0; place < plan->count; place++) {
        const relplan_step *step = &plan->steps[place];
        if (step->property.len == 0u || relbook_property(table, step->property) <= RELEASE_PROPERTY_LAST) continue;
        refused->line = step->line;
        return refuse(refused, RELEASE_UNKNOWN_PROPERTY);
    }
    return true;
}

static bool texts_good(relbook_desk *desk, const relbook_table *table, const relbook_order *order, release_ended *refused) {
    const char *text = (const char *)order->tail.bytes + order->event->name_bytes;
    core_str_t plan = {text, order->event->plan_bytes};
    core_str_t declaration = {text + order->event->plan_bytes, order->event->declaration_bytes};
    relplan_way way = order->event->way == RELEASE_AS_SWITCH ? RELPLAN_SWITCH : RELPLAN_FILE;
    reldecl_refusal unread = {0};
    relplan_refusal why = {0};
    if (!relplan_read(plan, way, &desk->plan, &why)) return refuse_plan(refused, &why);
    if (!reldecl_read(declaration, &desk->declaration, &unread)) return refuse_declaration(refused, &unread);
    if (!relplan_fits(&desk->plan, reldecl_person_no(&desk->declaration), &why)) return refuse_plan(refused, &why);
    if (!relplan_check(&desk->plan, &table->figures, &why)) return refuse_plan(refused, &why);
    return properties_known(&desk->plan, table, refused);
}

static bool number_good(const relbook_book *book, const release_ordered *event, release_ended *refused) {
    uint64_t last = relbook_last(book, event->project);
    const relbook_ended *entry = relbook_end_of(book, event->project, event->release);
    bool live = relbook_live(book, event->project, event->release) != NULL || (entry != NULL && entry->end.result == RELEASE_LIVE);
    if (event->release == 0u || event->release - 1u > last) return refuse(refused, RELEASE_NUMBER_JUMPS);
    if (event->release <= last) {
        refused->result = RELEASE_KNOWN;
        refused->reason = live ? RELEASE_WAS_LIVE : RELEASE_OLD_NUMBER;
        return false;
    }
    return relbook_project_room(book, event->project) || refuse(refused, RELEASE_PROJECTS_FULL);
}

static bool order_good(const relbook_book *book, const release_ordered *event, release_ended *refused) {
    if (event->way != RELEASE_AS_FILE && event->way != RELEASE_AS_SWITCH) return refuse(refused, RELEASE_WAY_NOT_SERVED);
    if (event->approval != 0u && event->approval_what == RELEASE_NO_YES) return refuse(refused, RELEASE_YES_OF_NO_KIND);
    if (memcmp(event->old_digest, event->new_digest, sizeof event->old_digest) == 0) {
        refused->result = RELEASE_NOTHING;
        return false;
    }
    return !relbook_barred(book, event->new_digest, event->approval_what, event->approval) || refuse(refused, RELEASE_WAS_STOPPED);
}

bool relbook_check(relbook_desk *desk, const relbook_table *table, const relbook_order *order, release_ended *refused) {
    const release_ordered *event = order->event;
    core_str_t name = {(const char *)order->tail.bytes, event->name_bytes};
    refused->release = event->release;
    refused->project = event->project;
    if (!number_good(&desk->after, event, refused) || !order_good(&desk->after, event, refused)) return false;
    if (!relbook_system_room(&desk->after, event->project, name)) return refuse(refused, RELEASE_SYSTEMS_FULL);
    if (!relbook_room(&desk->after, event->project, name)) return refuse(refused, RELEASE_BOOK_FULL);
    return texts_good(desk, table, order, refused);
}

static uint8_t stage_of(uint8_t kind) {
    static const uint8_t stages[RELPLAN_KINDS] = {
        [RELPLAN_SHADOW] = RELEASE_SHADOW, [RELPLAN_PERSON] = RELEASE_ONE_PERSON, [RELPLAN_COPY] = RELEASE_ON_A_COPY,
        [RELPLAN_SHARE] = RELEASE_A_SHARE, [RELPLAN_ALL] = RELEASE_TO_ALL,        [RELPLAN_ATTACH] = RELEASE_ATTACHED};
    return stages[kind];
}

static void add_property(release_moved *moved, const relbook_row *row, const relbook_table *table) {
    const relbook_step *next = &row->steps[row->step];
    uint32_t property = relbook_property(table, (core_str_t){row->text + next->property_at, next->property_bytes});
    if (property > RELEASE_PROPERTY_LAST) return;
    moved->property = property & UINT8_MAX;
    moved->value = next->value;
}

release_moved relbook_move(const relbook_row *row, const relbook_table *table) {
    const relbook_step *next = &row->steps[row->step];
    release_moved moved = {.release = row->release, .project = row->project, .share = row->parts, .value = row->value,
                           .property = row->property};
    moved.step = core_at_most_u16(row->step + 1u, RELEASE_STEPS_MOST);
    moved.stage = stage_of(next->kind);
    moved.by_whom = row->agreed_step == moved.step ? RELEASE_BY_PERSON : RELEASE_BY_PLAN;
    if (next->property_bytes > 0u) add_property(&moved, row, table);
    if (next->parts > 0u) moved.share = next->parts;
    if (moved.stage >= RELEASE_TO_ALL) moved.share = RELEASE_WHOLE;
    return moved;
}
