#include <stddef.h>
#include <string.h>

#include "lib/view/viewerscreens/src/viewerscreens_internal.h"

typedef struct viewerscreens_job {
    viewerscreens *screens;
    const viewerscreens_step *step;
    uint32_t slot;
    uint32_t index;
} viewerscreens_job;

static void *(*const volatile wipe_memory)(void *, int, size_t) = memset;

static void wipe_bytes(void *ptr, size_t len) {
    if (ptr != NULL && len > 0u) (void)wipe_memory(ptr, 0, len);
}

static bool array_bytes(size_t count, size_t each, size_t *out_bytes) {
    if (each > 0u && count > SIZE_MAX / each) return false;
    *out_bytes = count * each;
    return true;
}

static bool surface_mem_sound(size_t count, size_t each, const void *ptr) {
    size_t total = 0u;
    if (!array_bytes(count, each, &total)) return false;
    return total == 0u || ptr != NULL;
}

static bool surface_sound(const a2ui_view_surface_t *surface) {
    if (surface == NULL) return false;
    if (!surface_mem_sound(surface->caps.component_cap, sizeof *surface->mem.comps, surface->mem.comps)) return false;
    if (!surface_mem_sound(surface->caps.prop_cap, sizeof *surface->mem.props, surface->mem.props)) return false;
    if (!surface_mem_sound(surface->caps.data_cap, sizeof *surface->mem.data, surface->mem.data)) return false;
    return surface_mem_sound(surface->caps.text_cap, sizeof *surface->mem.text, surface->mem.text);
}

static void wipe_array(void *ptr, size_t count, size_t each) {
    size_t total = 0u;
    if (ptr != NULL && array_bytes(count, each, &total)) wipe_bytes(ptr, total);
}

static void wipe_surface(a2ui_view_surface_t *surface) {
    wipe_array(surface->mem.comps, surface->caps.component_cap, sizeof *surface->mem.comps);
    wipe_array(surface->mem.props, surface->caps.prop_cap, sizeof *surface->mem.props);
    wipe_array(surface->mem.data, surface->caps.data_cap, sizeof *surface->mem.data);
    wipe_array(surface->mem.text, surface->caps.text_cap, sizeof *surface->mem.text);
    a2ui_view_reset(surface);
}

a2ui_view_surface_t *viewerscreens_surface_at(
    const viewerscreens *screens,
    uint32_t slot,
    uint32_t index,
    bool want_now) {
    size_t pos = (size_t)slot * (size_t)screens->config.surface_count + (size_t)index;
    bool flipped = (screens->config.slots[slot].flipped & (1u << index)) != 0u;
    bool use_next = want_now ? !flipped : flipped;
    return use_next ? &screens->config.next[pos] : &screens->config.held[pos];
}

static void store_layout(viewerscreens_slot *slot_ptr, core_str_t layout) {
    if (layout.len > 0u) memmove(slot_ptr->layout, layout.ptr, layout.len);
    wipe_bytes(slot_ptr->layout + layout.len, sizeof slot_ptr->layout - layout.len);
    slot_ptr->layout_len = layout.len;
}

static void wipe_around_layout(viewerscreens_slot *slot_ptr) {
    const size_t before = offsetof(viewerscreens_slot, layout);
    const size_t after = before + sizeof slot_ptr->layout;
    void *whole = slot_ptr;
    unsigned char *bytes = whole;
    wipe_bytes(bytes, before);
    wipe_bytes(bytes + after, sizeof *slot_ptr - after);
}

static void clear_slot(viewerscreens *screens, uint32_t slot, core_str_t layout) {
    size_t base = (size_t)slot * (size_t)screens->config.surface_count;
    viewerscreens_slot *slot_ptr = &screens->config.slots[slot];
    wipe_around_layout(slot_ptr);
    store_layout(slot_ptr, layout);
    for (uint32_t index = 0u; index < screens->config.surface_count; index++) {
        wipe_surface(&screens->config.held[base + index]);
        wipe_surface(&screens->config.next[base + index]);
    }
    wipe_bytes(screens->config.scratch, sizeof *screens->config.scratch);
}

static bool config_ptrs_sound(const viewerscreens_config *config) {
    if (config == NULL || config->look == NULL || config->look->render == NULL) return false;
    if (config->slots == NULL || config->held == NULL || config->next == NULL) return false;
    return config->scratch != NULL && config->held != config->next;
}

static bool config_bounds_sound(const viewerscreens_config *config) {
    if (!config_ptrs_sound(config)) return false;
    if (config->slot_count < 1u || config->slot_count > VIEWERSCREENS_SLOTS_MAX) return false;
    return config->surface_count >= 1u && config->surface_count <= VIEWERSCREENS_SURFACES_MAX;
}

static bool config_sound(const viewerscreens_config *config) {
    size_t total;
    if (!config_bounds_sound(config)) return false;
    total = (size_t)config->slot_count * (size_t)config->surface_count;
    for (size_t index = 0u; index < total; index++) {
        if (!surface_sound(&config->held[index]) || !surface_sound(&config->next[index])) return false;
    }
    return true;
}

bool viewerscreens_init(viewerscreens *screens, const viewerscreens_config *config) {
    if (screens == NULL || !config_sound(config)) return false;
    wipe_bytes(screens, sizeof *screens);
    screens->config = *config;
    for (uint32_t index = 0u; index < VIEWERSCREENS_SURFACES_MAX; index++) {
        bool given = config->surface_marks != NULL && index < config->surface_count;
        screens->surface_marks[index] = given ? config->surface_marks[index] : VIEWERSCREENS_MARKS_ALL;
    }
    for (uint32_t slot = 0u; slot < config->slot_count; slot++) clear_slot(screens, slot, (core_str_t){NULL, 0u});
    return true;
}

static bool layout_sound(core_str_t layout) {
    if (layout.len > VIEWERSCREENS_LAYOUT_MAX) return false;
    return layout.len == 0u || layout.ptr != NULL;
}

bool viewerscreens_join(viewerscreens *screens, uint32_t slot, const viewerscreens_viewer *viewer) {
    viewerscreens_slot *slot_ptr;
    uint64_t person;
    if (screens == NULL || viewer == NULL || slot >= screens->config.slot_count) return false;
    if (!layout_sound(viewer->layout)) return false;
    person = viewer->person;
    clear_slot(screens, slot, viewer->layout);
    slot_ptr = &screens->config.slots[slot];
    slot_ptr->person = person;
    slot_ptr->active = true;
    return true;
}

bool viewerscreens_set_layout(viewerscreens *screens, uint32_t slot, core_str_t layout) {
    viewerscreens_slot *slot_ptr;
    if (screens == NULL || slot >= screens->config.slot_count || !layout_sound(layout)) return false;
    slot_ptr = &screens->config.slots[slot];
    if (!slot_ptr->active) return false;
    store_layout(slot_ptr, layout);
    slot_ptr->drawn = 0u;
    return true;
}

void viewerscreens_leave(viewerscreens *screens, uint32_t slot) {
    if (screens == NULL || slot >= screens->config.slot_count) return;
    clear_slot(screens, slot, (core_str_t){NULL, 0u});
}

static bool needs_draw(const viewerscreens_slot *slot_ptr, uint32_t index, uint64_t changed) {
    uint32_t bit = 1u << index;
    return (slot_ptr->drawn & bit) == 0u || (changed & slot_ptr->marks[index]) != 0u;
}

static bool prev_surface_usable(const viewerscreens_slot *slot_ptr, uint32_t bit, const a2ui_view_surface_t *surface) {
    if ((slot_ptr->present & bit) == 0u || (slot_ptr->broken & bit) != 0u) return false;
    return surface->surface_id.len <= VIEWERSCREENS_ID_MAX;
}

static a2ui_view_surface_t *swap_surface(const viewerscreens_job *job) {
    viewerscreens_slot *slot_ptr = &job->screens->config.slots[job->slot];
    uint32_t bit = 1u << job->index;
    a2ui_view_surface_t *now_before = viewerscreens_surface_at(job->screens, job->slot, job->index, true);
    a2ui_view_surface_t *now;
    slot_ptr->prev_gen[job->index] = prev_surface_usable(slot_ptr, bit, now_before) ? slot_ptr->now_gen[job->index] : 0u;
    slot_ptr->flipped ^= bit;
    now = viewerscreens_surface_at(job->screens, job->slot, job->index, true);
    a2ui_view_reset(now);
    slot_ptr->present &= ~bit;
    slot_ptr->broken &= ~bit;
    slot_ptr->gen++;
    slot_ptr->now_gen[job->index] = slot_ptr->gen;
    slot_ptr->drawn |= bit;
    return now;
}

static void record_draw(const viewerscreens_job *job, const viewerscreens_draw *draw, bool was_drawn, bool good) {
    viewerscreens_slot *slot_ptr = &job->screens->config.slots[job->slot];
    uint32_t bit = 1u << job->index;
    if (!good) {
        slot_ptr->broken |= bit;
        if (!was_drawn) slot_ptr->marks[job->index] = job->screens->surface_marks[job->index];
        a2ui_view_reset(draw->out);
        return;
    }
    slot_ptr->marks[job->index] = draw->marks;
    if (draw->out->surface_id.len > 0u) slot_ptr->present |= bit;
}

static void draw_one(const viewerscreens_job *job) {
    viewerscreens_slot *slot_ptr = &job->screens->config.slots[job->slot];
    uint32_t bit = 1u << job->index;
    bool was_drawn = (slot_ptr->drawn & bit) != 0u;
    uint64_t marks = was_drawn ? slot_ptr->marks[job->index] : job->screens->surface_marks[job->index];
    a2ui_view_surface_t *now;
    viewerscreens_viewer viewer;
    viewerscreens_draw draw;
    if (!needs_draw(slot_ptr, job->index, job->step->changed)) return;
    now = swap_surface(job);
    viewer = (viewerscreens_viewer){.person = slot_ptr->person, .layout = {slot_ptr->layout, slot_ptr->layout_len}};
    draw = (viewerscreens_draw){.state = job->step->state, .bytes = job->step->bytes, .slot = job->slot,
                                .viewer = &viewer, .surface = job->index, .marks = marks, .out = now,
                                .scratch = job->screens->config.scratch};
    record_draw(job, &draw, was_drawn, job->screens->config.look->render(&draw) == A2UI_VIEW_OK);
}

static bool same_press(const a2ui_press_t *left, const a2ui_press_t *right) {
    return left->session == right->session && left->input == right->input;
}

static void note_answer(viewerscreens *screens, uint32_t slot, const void *state) {
    viewerscreens_slot *slot_ptr = &screens->config.slots[slot];
    viewerscreens_answer *answer = &slot_ptr->answer;
    viewerscreens_viewer viewer;
    a2ui_press_t press = {0u, 0u};
    bool named;
    if (screens->config.look->answered == NULL || state == NULL) return;
    viewer = (viewerscreens_viewer){.person = slot_ptr->person, .layout = {slot_ptr->layout, slot_ptr->layout_len}};
    named = screens->config.look->answered(state, slot, &viewer, &press);
    if (!named) {
        answer->waiting = false;
        return;
    }
    if (answer->seen && same_press(&answer->press, &press)) return;
    *answer = (viewerscreens_answer){.press = press, .seen = true, .waiting = true};
}

void viewerscreens_refresh(viewerscreens *screens, uint32_t slot, const viewerscreens_step *step) {
    viewerscreens_job job;
    if (screens == NULL || step == NULL || screens->config.look == NULL) return;
    if (slot >= screens->config.slot_count || !screens->config.slots[slot].active) return;
    job = (viewerscreens_job){.screens = screens, .step = step, .slot = slot};
    for (uint32_t index = 0u; index < screens->config.surface_count; index++) {
        job.index = index;
        draw_one(&job);
    }
    note_answer(screens, slot, step->state);
}

void viewerscreens_refresh_all(viewerscreens *screens, const viewerscreens_step *step) {
    if (screens == NULL || step == NULL || screens->config.look == NULL) return;
    for (uint32_t slot = 0u; slot < screens->config.slot_count; slot++) {
        viewerscreens_refresh(screens, slot, step);
    }
}

uint32_t viewerscreens_skipped(const viewerscreens *screens, uint32_t slot) {
    if (screens == NULL || slot >= screens->config.slot_count) return 0u;
    return screens->config.slots[slot].open.skip_count;
}

uint64_t viewerscreens_gen(const viewerscreens *screens, uint32_t slot) {
    if (screens == NULL || slot >= screens->config.slot_count) return 0u;
    return screens->config.slots[slot].gen;
}

bool viewerscreens_active(const viewerscreens *screens, uint32_t slot) {
    if (screens == NULL || slot >= screens->config.slot_count) return false;
    return screens->config.slots[slot].active;
}

bool viewerscreens_viewer_of(const viewerscreens *screens, uint32_t slot, viewerscreens_viewer *out) {
    const viewerscreens_slot *slot_ptr;
    if (screens == NULL || out == NULL || slot >= screens->config.slot_count) return false;
    slot_ptr = &screens->config.slots[slot];
    if (!slot_ptr->active) return false;
    out->person = slot_ptr->person;
    out->layout = (core_str_t){slot_ptr->layout, slot_ptr->layout_len};
    return true;
}
