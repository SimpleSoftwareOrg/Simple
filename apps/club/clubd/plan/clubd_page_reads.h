#ifndef APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_READS_H
#define APPS_CLUB_CLUBD_PLAN_CLUBD_PAGE_READS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/view/may/may.h"
#include "lib/view/pagelook/pagelook.h"
#include "systems/venue/people/people/people.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum { CLUBD_PAGE_READS = 2 };

extern const screendoc_rules clubd_page_rules;

const void *clubd_page_state(const root_memory *memory, const char *name, size_t bytes);
const void *clubd_page_counted(const root_memory *memory, uint32_t homes, const char *name, size_t bytes);
uint32_t clubd_page_home(const char *state);
uint64_t clubd_page_store(const root_memory *memory, uint32_t homes);
pageserve_person clubd_page_person_of(const root_memory *memory, core_str_t email);
bool clubd_page_has_owner(const root_memory *memory);
bool clubd_page_rights(const root_memory *memory, uint32_t person, may_person *rights);
const venue_people_people *clubd_page_people(const root_memory *memory);
const people_owners *clubd_page_owners(const root_memory *memory);
uint32_t clubd_page_owner(const root_memory *memory, uint32_t place);
bool clubd_page_is_owner(const root_memory *memory, uint32_t person);
bool clubd_page_evening_over(const root_memory *memory, int64_t now_utc);
pagelook_state clubd_page_read(const root_memory *memory, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer);

#endif
