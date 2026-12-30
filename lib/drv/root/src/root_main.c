#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/src/root_internal.h"

static root_memory memory;

int32_t root_main(const root_config *config, int32_t count, char **words) {
    const root_words given = {.count = count, .words = words};
    const root_world *world = root_world_real();
    if (world == NULL) return ROOT_EXIT_FAILED;
    if (config != NULL && config->request_times) root_world_name_program();
    return root_run(world, &memory, config, &given);
}
