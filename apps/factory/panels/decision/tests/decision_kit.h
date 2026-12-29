#ifndef APPS_FACTORY_PANELS_DECISION_TESTS_DECISION_KIT_H
#define APPS_FACTORY_PANELS_DECISION_TESTS_DECISION_KIT_H

#include "apps/factory/panels/decision/decision.h"
#include "apps/factory/panels/panel/tests/panel_kit.h"

enum { DECISION_KIT_LIMIT = DECISION_PARTS + 1 };

void decision_kit_fill(decision_facts *facts, uint8_t kind);
void decision_kit_digest(uint8_t digest[PANEL_DIGEST_BYTES], uint8_t seed);
void decision_kit_guarded(decision_facts *facts, uint32_t total, uint32_t names);
__attribute__((warn_unused_result)) bool decision_kit_draws(const decision_facts *facts, uint32_t *parts_out);
__attribute__((warn_unused_result)) decision_press decision_kit_press(const decision_facts *facts, decision_action action, bool agreed);

#endif
