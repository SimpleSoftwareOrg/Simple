#include "apps/club/clubd/plan/clubd_page_plan_desk.h"
#include "apps/club/face/pages.h"
#include "systems/front/system/front_needs.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

pageblocks_rules clubd_plan_rules = {.documents = &club_documents, .needs = &front_needs,
                                     .classes = club_class_needs, .class_words = club_class_words,
                                     .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
                                     .viewer_classes = 1U << ROWS_CLASS_OPEN | 1U << ROWS_CLASS_MONEY};
static clubd_plan_desk held_plan;

clubd_plan_desk *clubd_plan_held(void) {
    if (held_plan.rules == NULL) clubd_plan_open(&held_plan, &clubd_plan_rules, clubd_screens_held());
    return &held_plan;
}

bool clubd_plan_fresh(const screenbook_book *book) {
    return clubd_plan_fresh_in(clubd_plan_held(), book);
}

const pageaddress_row *clubd_plan_row(const char *page) {
    return clubd_plan_row_in(clubd_plan_held(), page);
}

void clubd_plan_look(const clubd_try *tried) {
    clubd_plan_look_in(clubd_plan_held(), tried);
}

void clubd_plan_looked(void) {
    clubd_plan_looked_in(clubd_plan_held());
}

void clubd_plan_off_set(uint64_t off_bits) {
    clubd_plan_off_set_in(clubd_plan_held(), off_bits);
}

bool clubd_plan_leads(const may_asking *asking, const pageaddress_row *page) {
    return clubd_plan_leads_in(clubd_plan_held(), asking, page);
}

pageblocks_found clubd_plan_page(const clubd_plan_facts *facts, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    return clubd_plan_page_in(clubd_plan_held(), &(clubd_plan_asked){.facts = facts, .address = address, .ask = ask}, plan);
}

uint32_t clubd_plan_homes(const char *page) {
    return clubd_plan_homes_in(clubd_plan_held(), page);
}

uint32_t clubd_plan_homes_at(core_str_t address, const clubd_try *tried, screenshelf *shelf) {
    return clubd_plan_homes_at_in(clubd_plan_held(), address, tried, shelf);
}
