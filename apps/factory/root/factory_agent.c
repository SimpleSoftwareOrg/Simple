#include "apps/factory/root/factory_agent.h"

#include <string.h>

#include "apps/factory/container/container_policy.h"
#include "lib/base/core/narrow.h"

enum {
    FACTORY_MEMORY_MIB = 10240,
    FACTORY_MIB = 1048576,
    FACTORY_CPU_MILLIS = 6000,
    FACTORY_PIDS = 2048,
    FACTORY_COMMAND_WORDS = 2,
    FACTORY_RUN_MOUNTS = 3
};

const char factory_agent_image_setting[] = "FACTORY_AGENT_IMAGE";
const char factory_agent_key_setting[] = "FACTORY_MODEL_KEY_FILE";
const char factory_agent_toolchains_setting[] = "FACTORY_TOOLCHAINS";
const char factory_agent_scan_setting[] = "FACTORY_SCAN_FILE";
const char factory_agent_engine_setting[] = "FACTORY_ENGINE";
const char factory_agent_login_setting[] = "FACTORY_AGY_LOGIN_DIR";
const char factory_agent_out_setting[] = "FACTORY_AGY_OUT_DIR";
const char factory_agent_opencode_out_setting[] = "FACTORY_OPENCODE_OUT_DIR";
const char factory_agent_model_setting[] = "FACTORY_MODEL";

static const char agent_bad_image[] = "factory: FACTORY_AGENT_IMAGE must be <name>@sha256:<64 hex>, at most 256 bytes\n";
static const char agent_no_key[] = "factory: FACTORY_AGENT_IMAGE needs FACTORY_MODEL_KEY_FILE\n";
static const char agent_no_image[] =
    "factory: FACTORY_MODEL_KEY_FILE, FACTORY_TOOLCHAINS, FACTORY_SCAN_FILE, FACTORY_ENGINE, FACTORY_MODEL, "
    "FACTORY_AGY_LOGIN_DIR, FACTORY_AGY_OUT_DIR and FACTORY_OPENCODE_OUT_DIR need FACTORY_AGENT_IMAGE\n";
static const char agent_bad_engine[] = "factory: FACTORY_ENGINE must be opencode or agy\n";
static const char agent_bad_model[] =
    "factory: FACTORY_MODEL must be opencode-go/NAME for opencode or gemini-NAME for agy, NAME of at most 64 of a-z, 0-9, . and -\n";
static const char agent_no_login[] =
    "factory: FACTORY_ENGINE=agy needs FACTORY_AGY_LOGIN_DIR, the plain absolute path of the folder with agy's login\n";
static const char agent_no_out[] =
    "factory: FACTORY_ENGINE=agy needs FACTORY_AGY_OUT_DIR, the plain absolute path of the folder that holds 1/box, and "
    "2/box to 4/box for more runs, each made by a factory-out of its own\n";
static const char agent_no_opencode_out[] =
    "factory: FACTORY_ENGINE=opencode needs FACTORY_OPENCODE_OUT_DIR, the plain absolute path of the folder that holds 1/box, and "
    "2/box to 4/box for more runs, each made by a factory-out --program opencode of its own\n";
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
static const char agent_program[] = "factory-agent";
static const char agent_tools_place[] = "/work/repo/gate/toolchains/prefetched";
static const char agent_opencode_model[] = "opencode-go/deepseek-v4.1-flash";
static const char agent_opencode_names[] = "opencode-go/";
static const char agent_agy_model[] = "gemini-helium-high";
static const char agent_agy_names[] = "gemini-";
static const char agent_model_bytes[] = "abcdefghijklmnopqrstuvwxyz0123456789.-";
static const char agent_engine_opencode[] = "opencode";
static const char agent_engine_agy[] = "agy";
static const char agent_hosts_file[] = "/hosts";
static const char agent_stand_in_file[] = "/model.key";
static const char agent_first_box[] = "/1/box";
static const char *const agent_beside_boxes[CONTAINER_BESIDE] = {"/2/box", "/3/box", "/4/box"};
static const char agent_login_file[] = "/antigravity-cli/antigravity-oauth-token-unified";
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
        agent_mount(agent, (container_mount){.source = agent->toolchains, .target = agent_tools_place,
                                             .read_only = true});
    }
    if (!agent->real) return;
    if (agent->agy) {
        agent_mount(agent, (container_mount){.source = agent->login, .target = "/run/factory/agy-login", .read_only = true});
    } else {
        agent_mount(agent, (container_mount){.source = agent->stand_in, .target = "/run/factory/model.key", .read_only = true});
    }
    agent_mount(agent, (container_mount){.source = agent->out, .target = "/run/factory/out", .read_only = true});
    agent_mount(agent, (container_mount){.source = agent->hosts, .target = "/etc/hosts", .read_only = true});
}

static const char *agent_paths(factory_agent *agent, const factory_agent_settings *given) {
    if (!agent_keep(agent->toolchains, sizeof agent->toolchains, given->toolchains)) return agent_bad_path;
    if (!agent_keep(agent->scan, sizeof agent->scan, given->scan)) return agent_no_scan;
    if (!clone_rows_path_ok(agent->scan)) return agent_no_scan;
    if (!said_rows_beside(agent->scan, agent->said, sizeof agent->said)) return agent_no_scan;
    return disk_rows_beside(agent->scan, agent->disk, sizeof agent->disk) ? NULL : agent_no_scan;
}

static const char *agent_login(factory_agent *agent, core_str_t folder) {
    size_t len = folder.len;
    if (len == 0u || len + sizeof agent_login_file > sizeof agent->login) return agent_no_login;
    if (!agent_keep(agent->login, sizeof agent->login, folder) || !clone_rows_path_ok(agent->login)) return agent_no_login;
    memcpy(agent->key, agent->login, len);
    memcpy(agent->key + len, agent_login_file, sizeof agent_login_file);
    return NULL;
}

typedef struct agent_way {
    char *out;
    char *hosts;
    char *stand_in;
} agent_way;

static bool way_of(agent_way way, core_str_t folder, const char *box) {
    size_t len = folder.len;
    size_t tail = strlen(box);
    size_t file = way.stand_in == NULL ? sizeof agent_hosts_file : sizeof agent_stand_in_file;
    if (len + tail + file > CLONE_ROWS_PATH_MAX + 1u) return false;
    memcpy(way.out, folder.ptr, len);
    memcpy(way.out + len, box, tail + 1u);
    memcpy(way.hosts, way.out, len + tail);
    memcpy(way.hosts + len + tail, agent_hosts_file, sizeof agent_hosts_file);
    if (way.stand_in != NULL) {
        memcpy(way.stand_in, way.out, len + tail);
        memcpy(way.stand_in + len + tail, agent_stand_in_file, sizeof agent_stand_in_file);
    }
    return clone_rows_path_ok(way.out);
}

static bool agent_out(factory_agent *agent, core_str_t folder) {
    agent_way first = {agent->out, agent->hosts, agent->agy ? NULL : agent->stand_in};
    if (folder.len == 0u || !way_of(first, folder, agent_first_box)) return false;
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) {
        agent_way way = {agent->beside_out[index], agent->beside_hosts[index], agent->agy ? NULL : agent->beside_stand_in[index]};
        if (!way_of(way, folder, agent_beside_boxes[index])) return false;
    }
    return true;
}

static const char *agent_agy(factory_agent *agent, const factory_agent_settings *given) {
    const char *refusal = agent_login(agent, given->login);
    if (refusal != NULL) return refusal;
    return agent_out(agent, given->out) ? NULL : agent_no_out;
}

static const char *agent_secret(factory_agent *agent, const factory_agent_settings *given) {
    factory_model_rc key;
    if (agent->agy) return agent_agy(agent, given);
    key = factory_model_path(given->key, agent->key);
    if (key == FACTORY_MODEL_NONE) return agent_no_key;
    if (key != FACTORY_MODEL_OK) return factory_model_text(key);
    if (!container_source_allowed(agent->key)) return agent_bad_path;
    return agent_out(agent, given->opencode_out) ? NULL : agent_no_opencode_out;
}

static bool agent_engine(factory_agent *agent, core_str_t engine) {
    agent->agy = core_str_eq(engine, core_str_from_cstr(agent_engine_agy));
    return agent->agy || engine.len == 0u || core_str_eq(engine, core_str_from_cstr(agent_engine_opencode));
}

enum { AGENT_PROGRAM_WORD = 0, AGENT_ENGINE_OR_MODEL_WORD, AGENT_AGY_MODEL_WORD };

static bool agent_model(factory_agent *agent, core_str_t wanted) {
    const char *names = agent->agy ? agent_agy_names : agent_opencode_names;
    size_t head = strlen(names);
    core_str_t model = wanted.len > 0u ? wanted : core_str_from_cstr(agent->agy ? agent_agy_model : agent_opencode_model);
    if (model.len <= head || model.len > head + FACTORY_AGENT_NAME_MAX || memcmp(model.ptr, names, head) != 0) return false;
    memcpy(agent->model, model.ptr, model.len);
    agent->model[model.len] = 0;
    agent->command[AGENT_PROGRAM_WORD] = agent_program;
    agent->command[AGENT_ENGINE_OR_MODEL_WORD] = agent->agy ? agent_engine_agy : agent->model;
    agent->command[AGENT_AGY_MODEL_WORD] = agent->agy ? agent->model : NULL;
    return strspn(agent->model + head, agent_model_bytes) == model.len - head;
}

static bool agent_alone(const factory_agent_settings *given) {
    return given->key.len + given->toolchains.len + given->scan.len + given->engine.len + given->login.len + given->model.len +
               given->out.len + given->opencode_out.len ==
           0u;
}

static const char *agent_values(factory_agent *agent, const factory_agent_settings *given) {
    core_str_t image = given->image.len == 0u ? core_str_from_cstr(FACTORY_PLACEHOLDER) : given->image;
    const char *refusal;
    container_spec spec;
    agent->real = given->image.len > 0u;
    if (!agent_engine(agent, given->engine)) return agent_bad_engine;
    if (!agent_model(agent, given->model)) return agent_bad_model;
    if (!agent_keep(agent->image, sizeof agent->image, image)) return agent_bad_image;
    spec = factory_agent_spec(agent);
    if (!container_spec_ok(&spec)) return agent_bad_image;
    if (!agent->real) return agent_alone(given) ? NULL : agent_no_image;
    refusal = agent_secret(agent, given);
    return refusal == NULL ? agent_paths(agent, given) : refusal;
}

static void beside_mounts(factory_agent *agent, uint32_t beside) {
    container_mount *mounts = agent->beside_mounts[beside];
    memcpy(mounts, agent->mounts, sizeof agent->mounts);
    for (uint32_t index = 0; index < agent->mount_count; index++) {
        if (agent->mounts[index].source == agent->out) mounts[index].source = agent->beside_out[beside];
        if (agent->mounts[index].source == agent->hosts) mounts[index].source = agent->beside_hosts[beside];
        if (agent->mounts[index].source == agent->stand_in) mounts[index].source = agent->beside_stand_in[beside];
    }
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
    if (!container_run_list(&spec, &list)) return agent_bad_path;
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) {
        beside_mounts(agent, index);
        spec = factory_agent_beside(agent, index);
        if (!container_run_list(&spec, &list)) return agent_bad_path;
    }
    return NULL;
}

container_spec factory_agent_spec(const factory_agent *agent) {
    uint32_t words = agent->real && agent->agy ? FACTORY_AGENT_WORDS : FACTORY_COMMAND_WORDS;
    container_spec spec = {.docker = FACTORY_DOCKER, .prefix = FACTORY_PREFIX, .image = agent->image,
                           .command = agent->real ? agent->command : factory_placeholder_command,
                           .mounts = agent->mounts, .memory_bytes = (uint64_t)FACTORY_MEMORY_MIB * FACTORY_MIB,
                           .command_count = words, .mount_count = agent->mount_count,
                           .cpu_millis = FACTORY_CPU_MILLIS, .pids = FACTORY_PIDS,
                           .offline = agent->real};
    return spec;
}

static uint8_t beside_place(uint32_t index) {
    return core_at_most_u8(CONTAINER_SECOND_PLACE + index, CONTAINER_LAST_PLACE);
}

container_spec factory_agent_beside(const factory_agent *agent, uint32_t index) {
    container_spec spec = factory_agent_spec(agent);
    spec.mounts = agent->beside_mounts[index];
    spec.place = beside_place(index);
    return spec;
}

static void box_tools(factory_agent_box *box, const container_mount *tools) {
    box->mounts[box->mount_count] = *tools;
    for (uint32_t beside = 0; beside < CONTAINER_BESIDE; beside++) box->beside_mounts[beside][box->mount_count] = *tools;
    box->mount_count++;
}

static void box_mount(factory_agent_box *box, const factory_agent *agent, uint32_t index) {
    box->mounts[box->mount_count] = agent->mounts[index];
    for (uint32_t beside = 0; beside < CONTAINER_BESIDE; beside++) {
        box->beside_mounts[beside][box->mount_count] = agent->beside_mounts[beside][index];
    }
    box->mount_count++;
}

void factory_agent_box_of(const factory_agent *agent, const char *image, const char *tools, factory_agent_box *box) {
    const container_mount prefetched = {.source = tools, .target = agent_tools_place, .read_only = true};
    memset(box, 0, sizeof *box);
    box->image = agent->real ? image : agent->image;
    for (uint32_t index = 0; index < agent->mount_count; index++) {
        if (index == FACTORY_RUN_MOUNTS && tools[0] != 0) box_tools(box, &prefetched);
        if (agent->mounts[index].source == agent->toolchains) continue;
        box_mount(box, agent, index);
    }
}

container_spec factory_agent_box_spec(const factory_agent *agent, const factory_agent_box *box) {
    container_spec spec = factory_agent_spec(agent);
    spec.image = box->image;
    spec.mounts = box->mounts;
    spec.mount_count = box->mount_count;
    return spec;
}

container_spec factory_agent_box_beside(const factory_agent *agent, const factory_agent_box *box, uint32_t index) {
    container_spec spec = factory_agent_box_spec(agent, box);
    spec.mounts = box->beside_mounts[index];
    spec.place = beside_place(index);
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
