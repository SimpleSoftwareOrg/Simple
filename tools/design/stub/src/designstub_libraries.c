#include <string.h>

#include "tools/design/stub/src/designstub_internal.h"

static core_str_t prefix_of(const designstub_event *event) {
    return designstub_first_word(core_str_from_cstr(event->name));
}

static bool uses_prefix(const designstub_state *state, const designstub_subsys *sub, core_str_t prefix) {
    for (uint32_t index = 0; index < state->event_count; index++) {
        if (sub->uses[index] && core_str_eq(prefix_of(&state->events[index]), prefix)) return true;
    }
    return false;
}

static bool belongs_to_one_subsystem(const designstub_state *state, core_str_t prefix) {
    for (uint32_t index = 0; index < state->subsys_count; index++) {
        const designstub_subsys *sub = &state->subsystems[index];
        bool own_word = core_str_eq(core_str_from_cstr(sub->subsys_name), prefix);
        if (!own_word && uses_prefix(state, sub, prefix)) return false;
    }
    return true;
}

static uint32_t subsystems_that_use(const designstub_state *state, core_str_t prefix) {
    uint32_t count = 0u;
    for (uint32_t index = 0; index < state->subsys_count; index++) {
        if (uses_prefix(state, &state->subsystems[index], prefix)) count++;
    }
    return count;
}

static bool begin_library(designstub_state *state, uint32_t event_index, core_str_t prefix) {
    const designstub_event *event = &state->events[event_index];
    if (state->library_count == DESIGNSTUB_MAX_LIBRARIES) {
        return designstub_state_error(state, designstub_file_place(state, event->file, event->line),
                                      (designstub_msg){"too_many", "more than 16 draft libraries"});
    }
    designstub_library *library = &state->libraries[state->library_count++];
    (void)designstub_copy_cstr(library->name, sizeof library->name, prefix);
    library->first_event = event_index;
    return true;
}

static bool library_continues(const designstub_state *state, core_str_t prefix) {
    if (state->library_count == 0u) return false;
    return core_str_eq(core_str_from_cstr(state->libraries[state->library_count - 1u].name), prefix);
}

static bool place_event(designstub_state *state, uint32_t event_index) {
    designstub_event *event = &state->events[event_index];
    core_str_t prefix = prefix_of(event);
    if (belongs_to_one_subsystem(state, prefix) && subsystems_that_use(state, prefix) == 1u) return true;
    if (!library_continues(state, prefix) && !begin_library(state, event_index, prefix)) return false;
    event->library = state->library_count - 1u;
    state->libraries[event->library].event_count++;
    return true;
}

static void count_events(const designstub_state *state, designstub_subsys *sub) {
    for (uint32_t index = 0; index < state->event_count; index++) sub->event_count += sub->uses[index] ? 1u : 0u;
}

bool designstub_collect_libraries(designstub_state *state) {
    for (uint32_t index = 0; index < state->subsys_count; index++) count_events(state, &state->subsystems[index]);
    for (uint32_t index = 0; index < state->event_count; index++) {
        if (state->events[index].used && !place_event(state, index)) return false;
    }
    return true;
}
