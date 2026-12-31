#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootswap/src/rootswap_internal.h"
#include "lib/io/posix_own/posix_own.h"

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
    {offsetof(root_memory, pageline), sizeof rootswap_memories->pageline, "the line driver"},
    {offsetof(root_memory, times), sizeof rootswap_memories->times, "the request times"},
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

const char *rootswap_part(uintptr_t place) {
    if (pown_holds(&rootswap_one, sizeof rootswap_one, place)) return "the exchange";
    if (!pown_holds(rootswap_memories, sizeof rootswap_memories, place)) return NULL;
    return memory_part((place - pown_address(rootswap_memories)) % sizeof rootswap_memories[0]);
}

int32_t rootswap_main(const root_config *config, const rootswap_port *port, const root_words *words) {
    const root_world *world = root_world_real();
    root_crew crew;
    int32_t code;
    if (world == NULL || plis_set_limits(world->listener, SOCK_CONNECTIONS, ROOTSWAP_BACKLOG) != PLIS_OK) return ROOT_EXIT_FAILED;
    rootswap_one.port = *port;
    rootswap_one.words = *words;
    rootswap_one.read_back_most = ROOTSWAP_READ_BACK_COST;
    rootswap_watch(&rootswap_one, world);
    rootswap_one.running = (root_job){.world = &rootswap_one.world, .memory = &rootswap_memories[0], .config = config};
    rootswap_one.other = (root_job){.world = &rootswap_one.world, .memory = &rootswap_memories[1]};
    code = rootswap_start(&rootswap_one);
    while (code == ROOT_GOING) {
        if (rootswap_one.owes_wipe) rootswap_part_ways(&rootswap_one);
        pown_mark();
        code = rootswap_turn(&rootswap_one);
    }
    crew = root_crew_of(&rootswap_one.running);
    return root_exit(&crew, code);
}

static root_crew crew_that_rests(const root_world *world) {
    root_memory *memory = rootswap_one.running.memory == NULL ? &rootswap_memories[0] : rootswap_one.running.memory;
    return (root_crew){.world = world, .memory = memory, .program = ""};
}

bool rootswap_clear_begins(const root_world *world, const root_words *words, ports_kfs_t *data) {
    const root_crew crew = crew_that_rests(world);
    return root_args_parse(words, &crew.memory->args) && root_clear_begins(&crew, data);
}

bool rootswap_clear_ends(const root_world *world) {
    const root_crew crew = crew_that_rests(world);
    return root_clear_ends(&crew);
}
