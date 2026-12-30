#include <string.h>

#include "lib/drv/rootswap/src/rootswap_internal.h"

static bool open_place(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    const rootswap *swap = context;
    return swap->real->open(swap->real->context, place, path, files);
}

static void close_place(void *context, uint8_t place) {
    const rootswap *swap = context;
    swap->real->close(swap->real->context, place);
}

static bool stopping(void *context) {
    const rootswap *swap = context;
    return swap->real->stopping(swap->real->context);
}

static void say(void *context, const root_said *said) {
    rootswap *swap = context;
    size_t length = said->line.len < sizeof swap->said ? said->line.len : sizeof swap->said - 1u;
    swap->real->say(swap->real->context, said);
    if (!said->error) return;
    memcpy(swap->said, said->line.ptr, length);
    swap->said[length] = '\0';
}

void rootswap_watch(rootswap *swap, const root_world *real) {
    swap->real = real;
    swap->world = *real;
    swap->world.context = swap;
    swap->world.open = open_place;
    swap->world.close = close_place;
    swap->world.say = say;
    swap->world.stopping = stopping;
}

void rootswap_say_why(rootswap *swap, const char *sentence, evhost_rc result) {
    root_crew crew = root_crew_of(&swap->running);
    core_buf_t line;
    root_line_open(&crew, &line);
    root_line_put(&line, sentence);
    if (result != EVHOST_OK) root_line_put(&line, root_host_rc_name(result));
    root_line_say(&crew, &line, true);
}

void rootswap_say(rootswap *swap, const char *sentence) {
    rootswap_say_why(swap, sentence, EVHOST_OK);
}
