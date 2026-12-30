#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootswap/src/rootswap_internal.h"

enum { MEMORIES = 2 };

static rootswap swap;
static root_memory memories[MEMORIES];

static int32_t start(const root_words *words) {
    int32_t code = root_begin(&swap.running, words);
    if (code == ROOT_GOING) code = root_start(&swap.running);
    if (code == ROOT_GOING) code = root_serve_begin(&swap.running);
    return code;
}

int32_t rootswap_main(const root_config *config, const rootswap_port *port, const root_words *words) {
    const root_world *world = root_world_real();
    root_crew crew;
    int32_t code;
    if (world == NULL || plis_set_limits(world->listener, SOCK_CONNECTIONS, ROOTSWAP_BACKLOG) != PLIS_OK) return ROOT_EXIT_FAILED;
    swap.port = *port;
    swap.words = *words;
    swap.running = (root_job){.world = world, .memory = &memories[0], .config = config};
    swap.other = (root_job){.world = world, .memory = &memories[1]};
    code = start(words);
    while (code == ROOT_GOING) code = rootswap_turn(&swap);
    crew = root_crew_of(&swap.running);
    return root_exit(&crew, code);
}
