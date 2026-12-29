#ifndef SYSTEMS_HOUSE_CASES_CASES_AUDIT_TESTS_CASES_AUDIT_KIT_H
#define SYSTEMS_HOUSE_CASES_CASES_AUDIT_TESTS_CASES_AUDIT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/cases/cases_audit/cases_audit.h"

__attribute__((warn_unused_result)) bool audit_kit_fold(cases_audit_book *state, const ev_head *head, const void *payload);
__attribute__((warn_unused_result)) bool audit_kit_seen(cases_audit_book *state, int64_t time_us, const cases_viewed *event);
__attribute__((warn_unused_result)) bool audit_kit_sound(const cases_audit_book *state);

#endif
