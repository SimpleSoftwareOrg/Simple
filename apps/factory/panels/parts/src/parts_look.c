#include "apps/factory/panels/parts/parts.h"

static const parts_look look_states[PANEL_STATES] = {
    [PANEL_IS_UNKNOWN] = {.word = "Not known", .tone = "quiet"},
    [PANEL_IS_AT_WORK] = {.word = "At work", .tone = ""},
    [PANEL_IS_WAITING_PLACE] = {.word = "Waits for a place", .tone = "quiet"},
    [PANEL_IS_WAITING_ANSWER] = {.word = "Waits for an answer", .tone = "quiet"},
    [PANEL_IS_NEEDS_YOU] = {.word = "Needs you", .tone = "warning"},
    [PANEL_IS_STUCK] = {.word = "Stuck", .tone = "error"},
    [PANEL_IS_FAILED] = {.word = "Failed", .tone = "error"},
    [PANEL_IS_LIVE_SOME] = {.word = "Live for some", .tone = ""},
    [PANEL_IS_LIVE_YOU] = {.word = "Live only for you", .tone = ""},
    [PANEL_IS_DONE] = {.word = "Done", .tone = "success"},
    [PANEL_IS_TOO_FAST] = {.word = "Too fast", .tone = ""},
    [PANEL_IS_TOO_SLOW] = {.word = "Too slow", .tone = ""},
};

const parts_look *parts_look_of(uint8_t state) {
    return &look_states[state < PANEL_STATES ? state : PANEL_IS_UNKNOWN];
}
