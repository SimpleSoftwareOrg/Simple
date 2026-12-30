#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootsetup/rootsetup.h"

static const char *const HOST_RC_NAMES[] = {
    [EVHOST_OK] = "EVHOST_OK",
    [EVHOST_IDLE] = "EVHOST_IDLE",
    [EVHOST_ARG] = "EVHOST_ARG",
    [EVHOST_MEMORY] = "EVHOST_MEMORY",
    [EVHOST_WIRING] = "EVHOST_WIRING",
    [EVHOST_LOCKED] = "EVHOST_LOCKED",
    [EVHOST_POISONED] = "EVHOST_POISONED",
    [EVHOST_IO] = "EVHOST_IO",
    [EVHOST_NO_SPACE] = "EVHOST_NO_SPACE",
    [EVHOST_CORRUPT] = "EVHOST_CORRUPT",
    [EVHOST_CATALOG] = "EVHOST_CATALOG",
    [EVHOST_SYSTEMS] = "EVHOST_SYSTEMS",
    [EVHOST_SEQUENCE] = "EVHOST_SEQUENCE",
    [EVHOST_LINKS] = "EVHOST_LINKS",
    [EVHOST_GROUP] = "EVHOST_GROUP",
    [EVHOST_OUTLET] = "EVHOST_OUTLET",
    [EVHOST_REFUSALS] = "EVHOST_REFUSALS",
    [EVHOST_NOT_OPEN] = "EVHOST_NOT_OPEN",
    [EVHOST_NOT_INPUT] = "EVHOST_NOT_INPUT",
    [EVHOST_INVALID] = "EVHOST_INVALID",
    [EVHOST_FULL] = "EVHOST_FULL",
    [EVHOST_LOW_SPACE] = "EVHOST_LOW_SPACE",
    [EVHOST_DAMAGED] = "EVHOST_DAMAGED",
    [EVHOST_UNSAVED] = "EVHOST_UNSAVED",
    [EVHOST_UNREAD] = "EVHOST_UNREAD",
    [EVHOST_STATES] = "EVHOST_STATES",
    [EVHOST_PLACE] = "EVHOST_PLACE",
    [EVHOST_STRANGER] = "EVHOST_STRANGER",
    [EVHOST_SEALED] = "EVHOST_SEALED",
};

_Static_assert(sizeof HOST_RC_NAMES / sizeof HOST_RC_NAMES[0] == EVHOST_SEALED + 1, "every result has its name");

const char *root_host_rc_name(uint32_t result) {
    size_t count = sizeof HOST_RC_NAMES / sizeof HOST_RC_NAMES[0];
    if (result >= count) return "EVHOST_UNKNOWN";
    return HOST_RC_NAMES[result];
}

void root_line_open(const root_crew *crew, core_buf_t *line) {
    if (!core_buf_init(line, crew->memory->line, sizeof crew->memory->line)) {
        *line = (core_buf_t){.data = NULL, .cap = 0, .len = 0, .overflow = true};
        return;
    }
    root_line_put(line, crew->program);
    root_line_put(line, ": ");
}

void root_line_put(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

void root_say(const root_world *world, const root_said *said) {
    size_t length;
    world->say(world->context, said);
    if (!said->error || world->heard == NULL) return;
    length = said->line.len < ROOT_HEARD_BYTES ? said->line.len : ROOT_HEARD_BYTES - 1u;
    memcpy(world->heard->text, said->line.ptr, length);
    world->heard->text[length] = '\0';
}

void root_line_say(const root_crew *crew, core_buf_t *line, bool error) {
    root_said said = {.line = core_buf_str(line), .error = error};
    root_say(crew->world, &said);
}

void root_warn_on(const root_crew *crew, const char *text, core_str_t detail) {
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, text);
    core_buf_put_str(&line, detail);
    root_line_say(crew, &line, true);
}

void root_warn(const root_crew *crew, const char *text) { root_warn_on(crew, text, (core_str_t){NULL, 0}); }

int32_t root_fail_on(const root_crew *crew, const char *text, core_str_t detail) {
    root_warn_on(crew, text, detail);
    return ROOT_EXIT_FAILED;
}

int32_t root_fail(const root_crew *crew, const char *text) {
    return root_fail_on(crew, text, (core_str_t){NULL, 0});
}

void root_say_lines(const root_crew *crew, core_str_t lines) {
    size_t start = 0;
    for (size_t index = 0; index <= lines.len; index++) {
        if (index < lines.len && lines.ptr[index] != '\n') continue;
        if (index > start) root_warn_on(crew, "", (core_str_t){lines.ptr + start, index - start});
        start = index + 1;
    }
}
