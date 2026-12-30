#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootswap/src/rootswap_internal.h"

typedef struct part {
    size_t start;
    size_t bytes;
    const char *name;
} part;

rootswap rootswap_one;
root_memory rootswap_memories[ROOTSWAP_MEMORIES];

static const part parts[] = {
    {offsetof(root_memory, store), sizeof rootswap_memories->store, "the secrets"},
    {offsetof(root_memory, host), sizeof rootswap_memories->host, "the event host"},
    {offsetof(root_memory, loop), sizeof rootswap_memories->loop, "the loop"},
    {offsetof(root_memory, sockets), sizeof rootswap_memories->sockets, "the socket driver"},
    {offsetof(root_memory, calls), sizeof rootswap_memories->calls, "the driver of outside calls"},
    {offsetof(root_memory, stores), sizeof rootswap_memories->stores, "the blob driver"},
    {offsetof(root_memory, media), sizeof rootswap_memories->media, "the media driver"},
    {offsetof(root_memory, hooks), sizeof rootswap_memories->hooks, "the hooks driver"},
    {offsetof(root_memory, keys), sizeof rootswap_memories->keys, "the key page driver"},
    {offsetof(root_memory, pages), sizeof rootswap_memories->pages, "the pages driver"},
    {offsetof(root_memory, access), sizeof rootswap_memories->access, "the access table"},
    {offsetof(root_memory, wiring), sizeof rootswap_memories->wiring, "the wiring"},
    {offsetof(root_memory, hosting), sizeof rootswap_memories->hosting, "the settings of the event host"},
};

static const char *memory_part(size_t offset) {
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        if (offset - parts[index].start < parts[index].bytes) return parts[index].name;
    }
    return "the root";
}

const char *rootswap_part(const void *place) {
    uintptr_t from_swap = (uintptr_t)place - (uintptr_t)&rootswap_one;
    uintptr_t from_memories = (uintptr_t)place - (uintptr_t)rootswap_memories;
    if (from_swap < sizeof rootswap_one) return "the exchange";
    if (from_memories < sizeof rootswap_memories) return memory_part(from_memories % sizeof rootswap_memories[0]);
    return NULL;
}

static int32_t start(const root_words *words) {
    int32_t code = root_begin(&rootswap_one.running, words);
    if (code == ROOT_GOING) code = root_start(&rootswap_one.running);
    if (code == ROOT_GOING) code = root_serve_begin(&rootswap_one.running);
    return code;
}

int32_t rootswap_main(const root_config *config, const rootswap_port *port, const root_words *words) {
    const root_world *world = root_world_real();
    root_crew crew;
    int32_t code;
    if (world == NULL || plis_set_limits(world->listener, SOCK_CONNECTIONS, ROOTSWAP_BACKLOG) != PLIS_OK) return ROOT_EXIT_FAILED;
    rootswap_one.port = *port;
    rootswap_one.words = *words;
    rootswap_watch(&rootswap_one, world);
    rootswap_one.running = (root_job){.world = &rootswap_one.world, .memory = &rootswap_memories[0], .config = config};
    rootswap_one.other = (root_job){.world = &rootswap_one.world, .memory = &rootswap_memories[1]};
    code = start(words);
    while (code == ROOT_GOING) code = rootswap_turn(&rootswap_one);
    crew = root_crew_of(&rootswap_one.running);
    return root_exit(&crew, code);
}
