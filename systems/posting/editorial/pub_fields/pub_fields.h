#ifndef SYSTEMS_POSTING_EDITORIAL_PUB_FIELDS_PUB_FIELDS_H
#define SYSTEMS_POSTING_EDITORIAL_PUB_FIELDS_PUB_FIELDS_H

#include <stdint.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"
#include "systems/posting/shared/posting_pub_rules/posting_pub_rules.h"

__attribute__((warn_unused_result)) publications_reason publications_check_due_fields(const editorial_pub_due *event);
__attribute__((warn_unused_result)) publications_reason publications_check_flight_fields(const editorial_pub_in_flight *event);
__attribute__((warn_unused_result)) publications_reason publications_check_live_fields(const editorial_pub_live *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) publications_reason publications_check_failed_fields(const editorial_pub_failed *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) publications_reason publications_check_unknown_fields(const editorial_pub_unknown *event);
__attribute__((warn_unused_result)) publications_reason publications_check_wait_fields(const editorial_pub_waits_person *event, uint32_t tail_bytes);

#endif
