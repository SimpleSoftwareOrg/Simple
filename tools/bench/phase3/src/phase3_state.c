#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "tools/bench/phase3/phase3_new.h"

enum { SHOWN_BYTES = 8 };

typedef struct printing {
    const phase3_replay_room *room;
    core_buf_t *out;
    uint16_t system;
} printing;

static bool holds_addresses(const char *name) {
    return strcmp(name, "declare.table") == 0;
}

static bool print_selector(const printing *to, const char *name) {
    const phase3_replay_room *room = to->room;
    core_buf_t *out = to->out;
    uint16_t system = to->system;
    static const char digits[] = "0123456789abcdef";
    uint8_t sum[SHA256_BYTES];
    uint32_t bytes = 0;
    const void *state = evreplay_state(&room->replay, system, evreplay_selector(&room->replay, system, name), &bytes);
    if (state == NULL || holds_addresses(name)) return true;
    if (!sha256_of(state, bytes, sum)) return false;
    core_buf_put_str(out, core_str_from_cstr("state "));
    core_buf_put_str(out, core_str_from_cstr(club_application.systems[system]->name));
    core_buf_put_char(out, ' ');
    core_buf_put_str(out, core_str_from_cstr(name));
    core_buf_put_char(out, ' ');
    for (uint32_t index = 0; index < SHOWN_BYTES; index++) {
        core_buf_put_char(out, digits[sum[index] >> 4]);
        core_buf_put_char(out, digits[sum[index] & 15u]);
    }
    core_buf_put_char(out, '\n');
    return true;
}

static bool print_instances(const printing *to, const ev_instance *instances, uint16_t count) {
    for (uint16_t index = 0; index < count; index++) {
        const ev_module *module = instances[index].module;
        for (uint16_t at_one = 0; at_one < module->selector_count; at_one++) {
            if (!print_selector(to, module->selectors[at_one].name)) return false;
        }
    }
    return true;
}

bool phase3_state_print(const phase3_replay_room *room, core_buf_t *out) {
    for (uint16_t system = 0; system < club_application.system_count; system++) {
        const ev_system *declared = club_application.systems[system];
        const printing to = {.room = room, .out = out, .system = system};
        if (!print_instances(&to, declared->shared, declared->shared_count)) return false;
        for (uint16_t index = 0; index < declared->subsystem_count; index++) {
            const ev_subsystem *part = &declared->subsystems[index];
            if (!print_instances(&to, part->instances, part->instance_count)) return false;
        }
    }
    return !core_buf_overflow(out);
}
