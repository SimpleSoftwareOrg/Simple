#ifndef SYSTEMS_FACTORY_CREW_DESK_CATALOG_TESTS_CREW_DESK_KIT_H
#define SYSTEMS_FACTORY_CREW_DESK_CATALOG_TESTS_CREW_DESK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/factory_crew/desk/catalog/crew_desk_catalog.h"

enum { CREW_DESK_OWN_ENTRIES = 7, CREW_DESK_LARGEST = 32 + 20 * 40 };

void crew_desk_put(unsigned char *part, const ev_field *field, uint64_t value);
uint64_t crew_desk_get(const unsigned char *part, const ev_field *field);
uint32_t crew_desk_sample(const ev_entry *entry, bool most, unsigned char *payload);
evcat_validity crew_desk_verdict(const ev_entry *entry, const unsigned char *payload, uint32_t length);

#endif
