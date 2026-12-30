#ifndef SYSTEMS_FACTORY_CREW_WORK_CATALOG_TESTS_CREW_WORK_KIT_H
#define SYSTEMS_FACTORY_CREW_WORK_CATALOG_TESTS_CREW_WORK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"

enum { CREW_WORK_OWN_ENTRIES = 25, CREW_WORK_LARGEST = 56 + 512 };

__attribute__((warn_unused_result)) uint32_t crew_work_width(ev_scalar scalar);
void crew_work_put(unsigned char *payload, const ev_field *field, uint64_t value);
__attribute__((warn_unused_result)) uint64_t crew_work_get(const unsigned char *payload, const ev_field *field);
__attribute__((warn_unused_result)) uint32_t crew_work_sample(const ev_entry *entry, bool most, unsigned char *payload);
__attribute__((warn_unused_result)) evcat_validity crew_work_verdict(const ev_entry *entry, const unsigned char *payload, uint32_t length);
__attribute__((warn_unused_result)) bool crew_work_is_choice(const ev_field *field);

#endif
