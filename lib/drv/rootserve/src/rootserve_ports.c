#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"

static root_held listening(const root_memory *memory) {
    return (root_held){.media = memory->media.listening, .hooks = memory->hooks.listening,
                       .keys = memory->keys.listening, .pages = memory->pages.listening,
                       .line = memory->pageline.listening};
}

root_ports root_ports_left(const root_memory *memory) {
    return (root_ports){.held = listening(memory),
                        .media = mserve_still_open(&memory->media.server),
                        .hooks = hookserve_still_open(&memory->hooks.server),
                        .keys = keyserve_still_open(&memory->keys.server),
                        .pages = pageserve_still_open(&memory->pages.server),
                        .line = pageline_still_open(&memory->pageline.server)};
}

static void close_one(const root_crew *crew, bool wanted, plis_t *listener) {
    core_buf_t line;
    if (!wanted || plis_close(listener) == PLIS_OK) return;
    root_line_open(crew, &line);
    root_line_put(&line, "a listener that nobody needs any more was closed already");
    root_line_say(crew, &line, true);
}

static void close_apart(const root_crew *crew, root_held one, root_held other) {
    const root_world *world = crew->world;
    close_one(crew, one.media && !other.media, world->media_listener);
    close_one(crew, one.hooks && !other.hooks, world->hooks_listener);
    close_one(crew, one.keys && !other.keys, world->keys_listener);
    close_one(crew, one.pages && !other.pages, world->pages_listener);
    close_one(crew, one.line && !other.line, world->line_listener);
}

static void take_media_and_hooks(root_memory *memory, const root_ports *left) {
    if (left->held.media && memory->media.listening) mserve_take_over(&memory->media.server, left->media);
    if (left->held.hooks && memory->hooks.listening) hookserve_take_over(&memory->hooks.server, left->hooks);
}

static void take_pages_and_line(root_memory *memory, const root_ports *left) {
    if (left->held.keys && memory->keys.listening) keyserve_take_over(&memory->keys.server, left->keys);
    if (left->held.pages && memory->pages.listening) pageserve_take_over(&memory->pages.server, left->pages);
    if (left->held.line && memory->pageline.listening) pageline_take_over(&memory->pageline.server, left->line);
}

void root_ports_take(const root_crew *crew, const root_ports *left) {
    root_memory *memory = crew->memory;
    root_media_listen(crew);
    root_hooks_listen(crew);
    root_line_listen(crew);
    close_apart(crew, left->held, listening(memory));
    take_media_and_hooks(memory, left);
    take_pages_and_line(memory, left);
}

void root_ports_undo(const root_crew *crew, root_held held) {
    close_apart(crew, listening(crew->memory), held);
}
