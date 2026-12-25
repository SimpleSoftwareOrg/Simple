#include <string.h>

#include "lib/view/uiscreens/uiscreens.h"

static bool config_sound(const uiscreens_config *config) {
    if (config == NULL || config->look == NULL || config->look->render == NULL) return false;
    if (config->held == NULL || config->next == NULL || config->scratch == NULL) return false;
    return config->surface_count >= 1u && config->surface_count <= UISCREENS_SURFACES;
}

bool uiscreens_init(uiscreens *screens, const uiscreens_config *config) {
    if (screens == NULL || !config_sound(config)) return false;
    memset(screens, 0, sizeof *screens);
    screens->config = *config;
    screens->prev = config->held;
    screens->now = config->next;
    for (uint32_t index = 0; index < config->surface_count; index++) {
        a2ui_view_reset(&screens->prev[index]);
        a2ui_view_reset(&screens->now[index]);
    }
    return true;
}

static void draw_one(uiscreens *screens, const void *state, uint32_t bytes, uint32_t index) {
    uint32_t bit = 1u << index;
    a2ui_view_surface_t *surface = &screens->now[index];
    uiscreens_draw draw = {.state = state, .bytes = bytes, .surface = index, .out = surface,
                           .scratch = screens->config.scratch};
    a2ui_view_reset(surface);
    if (screens->config.look->render(&draw) != A2UI_VIEW_OK) {
        screens->broken |= bit;
        a2ui_view_reset(surface);
        return;
    }
    if (surface->surface_id.len > 0u) screens->present |= bit;
}

static bool same_press(const a2ui_press_t *left, const a2ui_press_t *right) {
    return left->session == right->session && left->input == right->input;
}

static void note_answer(uiscreens *screens, const void *state, uint32_t slot) {
    uiscreens_answer *answer = &screens->answers[slot];
    a2ui_press_t press = {0, 0};
    bool named = screens->config.look->answered(state, slot, &press);
    if (!named) answer->waiting = false;
    if (!named || (answer->seen && same_press(&answer->press, &press))) return;
    *answer = (uiscreens_answer){.press = press, .seen = true, .waiting = true};
}

static void note_answers(uiscreens *screens, const void *state) {
    if (screens->config.look->answered == NULL || state == NULL) return;
    for (uint32_t slot = 0; slot < UISCREENS_SLOTS; slot++) note_answer(screens, state, slot);
}

void uiscreens_refresh(uiscreens *screens, const void *state, uint32_t bytes) {
    a2ui_view_surface_t *swap;
    if (screens == NULL || screens->config.look == NULL) return;
    swap = screens->prev;
    screens->prev = screens->now;
    screens->now = swap;
    screens->present = 0u;
    screens->broken = 0u;
    screens->gen++;
    for (uint32_t index = 0; index < screens->config.surface_count; index++) draw_one(screens, state, bytes, index);
    note_answers(screens, state);
}

void uiscreens_reset(uiscreens *screens, uint32_t slot) {
    if (screens == NULL || slot >= UISCREENS_SLOTS) return;
    memset(&screens->open[slot], 0, sizeof screens->open[slot]);
    screens->answers[slot].waiting = false;
}

uint32_t uiscreens_skipped(const uiscreens *screens, uint32_t slot) {
    if (screens == NULL || slot >= UISCREENS_SLOTS) return 0u;
    return screens->open[slot].skip_count;
}

uint64_t uiscreens_gen(const uiscreens *screens) {
    return screens == NULL ? 0u : screens->gen;
}
