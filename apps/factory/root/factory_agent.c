#include "apps/factory/root/factory_agent.h"

#include <stdint.h>
#include <string.h>

enum {
    FACTORY_MEMORY_MIB = 4096,
    FACTORY_MIB = 1048576,
    FACTORY_CPU_MILLIS = 1500,
    FACTORY_PIDS = 256,
    FACTORY_COMMAND_WORDS = 2
};

const char factory_agent_image_setting[] = "FACTORY_IMAGE";
const char factory_agent_image_failure[] = "factory: FACTORY_IMAGE must be <name>@sha256:<64 hex>, at most 256 bytes\n";

static const char FACTORY_DOCKER[] = "/usr/bin/docker";
static const char FACTORY_PREFIX[] = "factory";
static const char FACTORY_PLACEHOLDER[] =
    "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c";
static const char *const factory_command[FACTORY_COMMAND_WORDS] = {
    "awk", "BEGIN{while(n<600){print(\"line\",++n);fflush();system(\"sleep\\0401\")}}"};

bool factory_agent_image(factory_agent *agent, core_str_t value) {
    container_spec spec;
    core_str_t image = value.len == 0u ? core_str_from_cstr(FACTORY_PLACEHOLDER) : value;
    memset(agent->image, 0, sizeof agent->image);
    if (image.len > CONTAINER_IMAGE_MAX) return false;
    memcpy(agent->image, image.ptr, image.len);
    spec = factory_agent_spec(agent);
    return container_spec_ok(&spec);
}

container_spec factory_agent_spec(const factory_agent *agent) {
    container_spec spec = {.docker = FACTORY_DOCKER, .prefix = FACTORY_PREFIX, .image = agent->image,
                           .command = factory_command, .command_count = FACTORY_COMMAND_WORDS,
                           .memory_bytes = (uint64_t)FACTORY_MEMORY_MIB * FACTORY_MIB,
                           .cpu_millis = FACTORY_CPU_MILLIS, .pids = FACTORY_PIDS};
    return spec;
}
