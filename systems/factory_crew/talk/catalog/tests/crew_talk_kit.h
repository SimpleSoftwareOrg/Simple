#ifndef SYSTEMS_FACTORY_CREW_TALK_CATALOG_TESTS_CREW_TALK_KIT_H
#define SYSTEMS_FACTORY_CREW_TALK_CATALOG_TESTS_CREW_TALK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/factory_crew/talk/catalog/crew_talk_catalog.h"

enum { CREW_TALK_OWN_ENTRIES = 7, CREW_TALK_LARGEST = 48 + 4096 };

__attribute__((warn_unused_result)) uint32_t crew_talk_width(ev_scalar scalar);
void crew_talk_put(unsigned char *payload, const ev_field *field, uint64_t value);
__attribute__((warn_unused_result)) uint64_t crew_talk_get(const unsigned char *payload, const ev_field *field);
__attribute__((warn_unused_result)) uint32_t crew_talk_sample(const ev_entry *entry, bool most, unsigned char *payload);
__attribute__((warn_unused_result)) evcat_validity crew_talk_verdict(const ev_entry *entry, const unsigned char *payload, uint32_t length);
__attribute__((warn_unused_result)) bool crew_talk_is_choice(const ev_field *field);

#endif
