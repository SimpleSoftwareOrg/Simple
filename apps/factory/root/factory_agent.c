#include "apps/factory/root/factory_agent.h"

#include <string.h>

enum {
    FACTORY_MEMORY_MIB = 8192,
    FACTORY_MIB = 1048576,
    FACTORY_CPU_MILLIS = 6000,
    FACTORY_PIDS = 2048,
    FACTORY_COMMAND_WORDS = 2
};

const char factory_agent_image_setting[] = "FACTORY_AGENT_IMAGE";
const char factory_agent_key_setting[] = "FACTORY_MODEL_KEY_FILE";
const char factory_agent_toolchains_setting[] = "FACTORY_TOOLCHAINS";
const char factory_agent_scan_setting[] = "FACTORY_SCAN_FILE";

static const char agent_bad_image[] = "factory: FACTORY_AGENT_IMAGE must be <name>@sha256:<64 hex>, at most 256 bytes\n";
static const char agent_no_key[] = "factory: FACTORY_AGENT_IMAGE needs FACTORY_MODEL_KEY_FILE\n";
static const char agent_no_image[] =
    "factory: FACTORY_MODEL_KEY_FILE, FACTORY_TOOLCHAINS and FACTORY_SCAN_FILE need FACTORY_AGENT_IMAGE\n";
static const char agent_no_scan[] = "factory: FACTORY_AGENT_IMAGE needs FACTORY_SCAN_FILE, the absolute path of factory-scan\n";
static const char agent_bad_path[] =
    "factory: the data directory, the key file and the toolchains must be plain absolute paths outside the system's and the "
    "users' directories\n";

static const char FACTORY_DOCKER[] = "/usr/bin/docker";
static const char FACTORY_NO_SCAN[] = "/usr/bin/factory-scan";
static const char FACTORY_NO_SAID[] = "/usr/bin/factory-said";
static const char FACTORY_NO_DISK[] = "/usr/bin/factory-disk";
static const char FACTORY_NO_KEY[] = "/dev/null";
static const char FACTORY_PREFIX[] = "factory";
static const char FACTORY_PLACEHOLDER[] =
    "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c";
static const char *const factory_agent_command[FACTORY_COMMAND_WORDS] = {"factory-agent", "opencode-go/deepseek-v4.1-flash"};
static const char *const factory_placeholder_command[FACTORY_COMMAND_WORDS] = {
    "awk", "BEGIN{while(n<600){print(\"line\",++n)>\"/dev/stderr\";fflush();system(\"sleep\\0401\")}}"};

static bool agent_keep(char *into, size_t cap, core_str_t value) {
    if (value.len >= cap) return false;
    if (value.len > 0u) memcpy(into, value.ptr, value.len);
    into[value.len] = 0;
    return true;
}

static void agent_mount(factory_agent *agent, container_mount mount) {
    agent->mounts[agent->mount_count] = mount;
    agent->mount_count++;
}

static void agent_mounts(factory_agent *agent, const factory_agent_places *places) {
    agent_mount(agent, (container_mount){.source = places->runs, .target = "/work/repo", .per_run = true});
    agent_mount(agent, (container_mount){.source = places->caches, .target = "/cache", .per_run = true});
    agent_mount(agent, (container_mount){.source = places->briefs, .target = "/work/brief", .per_run = true, .read_only = true});
    if (agent->toolchains[0] != 0) {
        agent_mount(agent, (container_mount){.source = agent->toolchains, .target = "/work/repo/gate/toolchains/prefetched",
                                             .read_only = true});
    }
    if (agent->key[0] != 0) {
        agent_mount(agent, (container_mount){.source = agent->key, .target = "/run/factory/model.key", .read_only = true});
    }
}

static const char *agent_paths(factory_agent *agent, const factory_agent_settings *given) {
    if (!agent_keep(agent->toolchains, sizeof agent->toolchains, given->toolchains)) return agent_bad_path;
    if (!agent_keep(agent->scan, sizeof agent->scan, given->scan)) return agent_no_scan;
    if (!clone_rows_path_ok(agent->scan)) return agent_no_scan;
    if (!said_rows_beside(agent->scan, agent->said, sizeof agent->said)) return agent_no_scan;
    return disk_rows_beside(agent->scan, agent->disk, sizeof agent->disk) ? NULL : agent_no_scan;
}

static const char *agent_values(factory_agent *agent, const factory_agent_settings *given) {
    core_str_t image = given->image.len == 0u ? core_str_from_cstr(FACTORY_PLACEHOLDER) : given->image;
    factory_model_rc key = factory_model_path(given->key, agent->key);
    container_spec spec;
    agent->real = given->image.len > 0u;
    if (!agent_keep(agent->image, sizeof agent->image, image)) return agent_bad_image;
    spec = factory_agent_spec(agent);
    if (!container_spec_ok(&spec)) return agent_bad_image;
    if (!agent->real) return given->key.len + given->toolchains.len + given->scan.len == 0u ? NULL : agent_no_image;
    if (key == FACTORY_MODEL_NONE) return agent_no_key;
    return key == FACTORY_MODEL_OK ? agent_paths(agent, given) : factory_model_text(key);
}

const char *factory_agent_refusal(factory_agent *agent, const factory_agent_settings *given,
                                  const factory_agent_places *places) {
    static container_list list;
    const char *refusal;
    container_spec spec;
    memset(agent, 0, sizeof *agent);
    refusal = agent_values(agent, given);
    if (refusal != NULL) return refusal;
    agent_mounts(agent, places);
    spec = factory_agent_spec(agent);
    return container_run_list(&spec, &list) ? NULL : agent_bad_path;
}

container_spec factory_agent_spec(const factory_agent *agent) {
    container_spec spec = {.docker = FACTORY_DOCKER, .prefix = FACTORY_PREFIX, .image = agent->image,
                           .command = agent->real ? factory_agent_command : factory_placeholder_command,
                           .mounts = agent->mounts, .memory_bytes = (uint64_t)FACTORY_MEMORY_MIB * FACTORY_MIB,
                           .command_count = FACTORY_COMMAND_WORDS, .mount_count = agent->mount_count,
                           .cpu_millis = FACTORY_CPU_MILLIS, .pids = FACTORY_PIDS};
    return spec;
}

scan_rows_spec factory_agent_scan(const factory_agent *agent, const char *blobs) {
    scan_rows_spec spec = {.scan = FACTORY_NO_SCAN, .key_file = FACTORY_NO_KEY, .blobs = blobs};
    if (agent->real) spec = (scan_rows_spec){.scan = agent->scan, .key_file = agent->key, .blobs = blobs};
    return spec;
}

said_rows_spec factory_agent_said(const factory_agent *agent, const char *blobs) {
    said_rows_spec spec = {.said = FACTORY_NO_SAID, .key_file = FACTORY_NO_KEY, .blobs = blobs};
    if (agent->real) spec = (said_rows_spec){.said = agent->said, .key_file = agent->key, .blobs = blobs};
    return spec;
}

disk_rows_spec factory_agent_disk(const factory_agent *agent, const char *work, const char *roots) {
    disk_rows_spec spec = {.disk = FACTORY_NO_DISK, .work = work, .roots = roots};
    if (agent->real) spec.disk = agent->disk;
    return spec;
}
