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
}

void uiscreens_reset(uiscreens *screens, uint32_t slot) {
    if (screens == NULL || slot >= UISCREENS_SLOTS) return;
    memset(&screens->open[slot], 0, sizeof screens->open[slot]);
}

uint32_t uiscreens_skipped(const uiscreens *screens, uint32_t slot) {
    if (screens == NULL || slot >= UISCREENS_SLOTS) return 0u;
    return screens->open[slot].skip_count;
}

uint64_t uiscreens_gen(const uiscreens *screens) {
    return screens == NULL ? 0u : screens->gen;
}
