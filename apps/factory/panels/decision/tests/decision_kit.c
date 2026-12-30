#include "apps/factory/panels/decision/tests/decision_kit.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"

static uint32_t decision_kit_drawn;

static uint32_t decision_kit_wrap(panels_pen *pen, const void *facts) {
    decision_kit_drawn = decision_draw(pen, facts);
    return decision_kit_drawn;
}

void decision_kit_digest(uint8_t digest[PANEL_DIGEST_BYTES], uint8_t seed) {
    for (uint32_t index = 0; index < PANEL_DIGEST_BYTES; index++) {
        digest[index] = testfit_low_u8((int64_t)(seed + index * 7U + 1U));
    }
}

void decision_kit_guarded(decision_facts *facts, uint32_t total, uint32_t names) {
    static const char *const files[PANEL_GUARDED_MOST] = {
        "lib/auth/keys.c",
        "apps/factory/panel_rules.toml",
        "apps/factory/routes.h",
        "docs/rules.md",
    };
    memset(facts->guarded, 0, sizeof facts->guarded);
    facts->guarded_total = total;
    for (uint32_t index = 0; index < names && index < PANEL_GUARDED_MOST; index++) {
        panel_words_set(&facts->guarded[index], core_str_from_cstr(files[index]));
    }
}

static void decision_kit_metrics(decision_facts *facts) {
    facts->met = 5;
    facts->not_met = 1;
    facts->not_checked = 3;
    facts->passed = 4;
    facts->failed = 1;
    facts->pending = 2;
    facts->change.files = 3;
    facts->change.added = 38;
    facts->change.removed = 2;
    facts->change.marks = 2;
    facts->change.parts = 3;
    facts->change.opened = 3;
}

void decision_kit_fill(decision_facts *facts, uint8_t kind) {
    memset(facts, 0, sizeof *facts);
    facts->head = panel_kit_head();
    facts->run = 41;
    facts->tries = 2;
    facts->issue = 1662;
    facts->pull = 12;
    facts->kind = kind;
    facts->state = kind == PANEL_ENTRY_READY ? PANEL_IS_NEEDS_YOU : PANEL_IS_FAILED;
    facts->has = PANEL_HAS_POINTS | PANEL_HAS_CHECKS | PANEL_HAS_CHANGE | PANEL_HAS_MARKS | PANEL_HAS_GUARDED | PANEL_HAS_PULL;
    facts->can = PANEL_CAN_PUBLISH | PANEL_CAN_DISCARD | PANEL_CAN_SEND_BACK;
    if (kind == PANEL_ENTRY_FAILED) facts->can |= PANEL_CAN_RETRY;
    decision_kit_metrics(facts);
    decision_kit_digest(facts->change.digest, 11);
    panel_words_set(&facts->title, core_str_from_cstr("Fix parser bounds"));
    panel_words_set(&facts->ending, core_str_from_cstr(kind == PANEL_ENTRY_READY ? "all steps ran" : "tests failed"));
    decision_kit_guarded(facts, 0, 0);
}

bool decision_kit_draws(const decision_facts *facts, uint32_t *parts_out) {
    const panel_kit_panel panel = {.name = "decision", .draw = decision_kit_wrap, .parts_max = DECISION_KIT_LIMIT};
    bool drawn = panel_kit_draws(&panel, facts);
    if (parts_out != NULL) *parts_out = decision_kit_drawn;
    return drawn;
}

decision_press decision_kit_press(const decision_facts *facts, decision_action action, bool agreed) {
    decision_press press = {.run = facts->run, .action = action, .agreed = agreed};
    memcpy(press.digest, facts->change.digest, PANEL_DIGEST_BYTES);
    return press;
}
