#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"

static root_held listening(const root_memory *memory) {
    return (root_held){.media = memory->media.listening, .hooks = memory->hooks.listening,
                       .keys = memory->keys.listening, .pages = memory->pages.listening};
}

root_ports root_ports_left(const root_memory *memory) {
    return (root_ports){.held = listening(memory),
                        .media = mserve_still_open(&memory->media.server),
                        .hooks = hookserve_still_open(&memory->hooks.server),
                        .keys = keyserve_still_open(&memory->keys.server),
                        .pages = pageserve_still_open(&memory->pages.server)};
}

static void close_apart(const root_crew *crew, root_held one, root_held other) {
    const root_world *world = crew->world;
    if (one.media && !other.media) (void)plis_close(world->media_listener);
    if (one.hooks && !other.hooks) (void)plis_close(world->hooks_listener);
    if (one.keys && !other.keys) (void)plis_close(world->keys_listener);
    if (one.pages && !other.pages) (void)plis_close(world->pages_listener);
}

void root_ports_take(const root_crew *crew, const root_ports *left) {
    root_memory *memory = crew->memory;
    root_media_listen(crew);
    root_hooks_listen(crew);
    close_apart(crew, left->held, listening(memory));
    if (left->held.media && memory->media.listening) mserve_take_over(&memory->media.server, left->media);
    if (left->held.hooks && memory->hooks.listening) hookserve_take_over(&memory->hooks.server, left->hooks);
    if (left->held.keys && memory->keys.listening) keyserve_take_over(&memory->keys.server, left->keys);
    if (left->held.pages && memory->pages.listening) pageserve_take_over(&memory->pages.server, left->pages);
}

void root_ports_undo(const root_crew *crew, root_held held) {
    close_apart(crew, listening(crew->memory), held);
}
