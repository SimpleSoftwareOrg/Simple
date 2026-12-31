#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_READS_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_READS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/view/may/may.h"
#include "lib/view/pagelook/pagelook.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/people/people/people.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { CLUBD_PAGE_READS = 2 };

typedef struct clubd_page_reads_room {
    const root_page_ports *ports;
    calendar_view_scratch nights;
    view_shifts_scratch shifts;
} clubd_page_reads_room;

extern const screendoc_rules clubd_page_rules;

__attribute__((warn_unused_result)) const void *clubd_page_state(const root_page_ports *ports, const char *name, size_t bytes);
__attribute__((warn_unused_result)) const void *clubd_page_counted(const root_page_ports *ports, uint32_t homes, const char *name, size_t bytes);
__attribute__((warn_unused_result)) uint32_t clubd_page_home(const char *state);
__attribute__((warn_unused_result)) uint64_t clubd_page_store(const root_page_ports *ports, uint32_t homes);
__attribute__((warn_unused_result)) pageserve_person clubd_page_person_of(const root_page_ports *ports, core_str_t email);
__attribute__((warn_unused_result)) bool clubd_page_has_owner(const root_page_ports *ports);
__attribute__((warn_unused_result)) bool clubd_page_rights(const root_page_ports *ports, uint32_t person, may_person *rights);
__attribute__((warn_unused_result)) const venue_people_people *clubd_page_people(const root_page_ports *ports);
__attribute__((warn_unused_result)) const people_owners *clubd_page_owners(const root_page_ports *ports);
__attribute__((warn_unused_result)) uint32_t clubd_page_owner(const root_page_ports *ports, uint32_t place);
__attribute__((warn_unused_result)) bool clubd_page_is_owner(const root_page_ports *ports, uint32_t person);
__attribute__((warn_unused_result)) bool clubd_page_evening_over(clubd_page_reads_room *room, int64_t now_utc);
__attribute__((warn_unused_result)) pagelook_state clubd_page_read(clubd_page_reads_room *room, const pagelook_ask *ask, const pagelook_source *source,
                                                                   pagelook_answer *answer);

#endif
