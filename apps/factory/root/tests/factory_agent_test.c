#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/root/factory_agent.h"
#include "ctest/ctest.h"

enum { LONG_VALUE = 1100 };

static const char local_image[] = "factory-agent@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static const factory_agent_places places = {
    .runs = "/srv/factory/work/runs", .caches = "/srv/factory/work/cache", .briefs = "/srv/factory/work/briefs"};
static factory_agent agent;
static container_list list;
static char text[CONTAINER_PROBE_BYTES];
static char long_value[LONG_VALUE + 1];

static const char *refusal_with(const char *image, const char *key, const char *toolchains, const char *scan) {
    factory_agent_settings given = {.image = core_str_from_cstr(image), .key = core_str_from_cstr(key),
                                    .toolchains = core_str_from_cstr(toolchains), .scan = core_str_from_cstr(scan),
                                    .opencode_out = core_str_from_cstr(image[0] == 0 ? "" : "/data/go")};
    return factory_agent_refusal(&agent, &given, &places);
}

static const char *refusal_of(const char *image, const char *key, const char *toolchains) {
    return refusal_with(image, key, toolchains, image[0] == 0 ? "" : "/srv/bin/factory-scan");
}

static const char *agy_refusal(const char *login, const char *model) {
    factory_agent_settings given = {.image = core_str_from_cstr(local_image),
                                    .key = core_str_from_cstr("/data/secrets/model.key"),
                                    .scan = core_str_from_cstr("/srv/bin/factory-scan"),
                                    .engine = core_str_from_cstr("agy"), .login = core_str_from_cstr(login),
                                    .out = core_str_from_cstr("/data/out"), .opencode_out = core_str_from_cstr("/data/go"),
                                    .model = core_str_from_cstr(model)};
    return factory_agent_refusal(&agent, &given, &places);
}

static const char *engine_refusal(const char *engine, const char *model) {
    factory_agent_settings given = {.image = core_str_from_cstr(local_image),
                                    .key = core_str_from_cstr("/data/secrets/model.key"),
                                    .scan = core_str_from_cstr("/srv/bin/factory-scan"),
                                    .engine = core_str_from_cstr(engine), .login = core_str_from_cstr("/data/secrets/login"),
                                    .out = core_str_from_cstr("/data/out"), .opencode_out = core_str_from_cstr("/data/go"),
                                    .model = core_str_from_cstr(model)};
    return factory_agent_refusal(&agent, &given, &places);
}

static const char *const opencode_at_main[] = {
    "/usr/bin/docker",
    "run",
    "--init",
    "--name=factory-42",
    "--user=1000:1000",
    "--cap-drop=ALL",
    "--security-opt=no-new-privileges",
    "--read-only",
    "--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824",
    "--network=none",
    "--env=HOME=/tmp/home",
    "--volume=/srv/factory/work/runs/42:/work/repo",
    "--volume=/srv/factory/work/cache/42:/cache",
    "--volume=/srv/factory/work/briefs/42:/work/brief:ro",
    "--volume=/data/toolchains:/work/repo/gate/toolchains/prefetched:ro",
    "--volume=/data/go/1/box/model.key:/run/factory/model.key:ro",
    "--volume=/data/go/1/box:/run/factory/out:ro",
    "--volume=/data/go/1/box/hosts:/etc/hosts:ro",
    "--tmpfs=/run/factory/tmp:rw,exec,nosuid,nodev,size=2147483648,mode=1777",
    "--memory=10737418240",
    "--memory-swap=10737418240",
    "--ulimit=core=0",
    "--cpus=6.000",
    "--pids-limit=2048",
    "factory-agent@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
    "factory-agent",
    "opencode-go/deepseek-v4.1-flash",
};

static const char *const agy_at_main[] = {
    "/usr/bin/docker",
    "run",
    "--init",
    "--name=factory-42",
    "--user=1000:1000",
    "--cap-drop=ALL",
    "--security-opt=no-new-privileges",
    "--read-only",
    "--tmpfs=/tmp:rw,nosuid,nodev,size=1073741824",
    "--network=none",
    "--env=HOME=/tmp/home",
    "--volume=/srv/factory/work/runs/42:/work/repo",
    "--volume=/srv/factory/work/cache/42:/cache",
    "--volume=/srv/factory/work/briefs/42:/work/brief:ro",
    "--volume=/data/secrets/login:/run/factory/agy-login:ro",
    "--volume=/data/out/1/box:/run/factory/out:ro",
    "--volume=/data/out/1/box/hosts:/etc/hosts:ro",
    "--tmpfs=/run/factory/tmp:rw,exec,nosuid,nodev,size=2147483648,mode=1777",
    "--memory=10737418240",
    "--memory-swap=10737418240",
    "--ulimit=core=0",
    "--cpus=6.000",
    "--pids-limit=2048",
    "factory-agent@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
    "factory-agent",
    "agy",
    "gemini-helium-high",
};

static bool refused_for(const char *refusal, const char *word) {
    return refusal != NULL && strstr(refusal, word) != NULL;
}

static bool argument(const char *word) {
    container_spec spec = factory_agent_spec(&agent);
    size_t len;
    if (!container_run_list(&spec, &list)) return false;
    len = container_render(&list, (container_fill){.run_id = 42u}, text, sizeof text);
    for (size_t start = 0; start < len; start += strlen(text + start) + 1u) {
        if (strcmp(text + start, word) == 0) return true;
    }
    return false;
}

static const char *joined(void) {
    container_spec spec = factory_agent_spec(&agent);
    size_t len;
    if (!container_run_list(&spec, &list)) return "/data/secrets";
    len = container_render(&list, (container_fill){.run_id = 42u}, text, sizeof text);
    for (size_t index = 0; index + 1u < len; index++) text[index] = text[index] == 0 ? ' ' : text[index];
    return len == 0u ? "/data/secrets" : text;
}

static void t_no_setting_runs_the_placeholder(ctest_t *test) {
    container_spec spec;
    CHECK(test, refusal_of("", "", "") == NULL);
    spec = factory_agent_spec(&agent);
    CHECK_EQ_MEM(test, spec.image, 15u, "busybox@sha256:", 15u);
    CHECK_EQ_STR(test, spec.command[0], "awk");
    CHECK_EQ_U64(test, spec.mount_count, 3u);
    CHECK(test, container_spec_ok(&spec));
}

static void t_the_agent_gets_its_seven_mounts(ctest_t *test) {
    container_spec spec;
    CHECK(test, refusal_of(local_image, "/data/secrets/model.key", "/data/toolchains") == NULL);
    spec = factory_agent_spec(&agent);
    CHECK_EQ_STR(test, spec.image, local_image);
    CHECK_EQ_STR(test, spec.command[0], "factory-agent");
    CHECK_EQ_STR(test, spec.command[1], "opencode-go/deepseek-v4.1-flash");
    CHECK_EQ_U64(test, spec.mount_count, 7u);
    CHECK(test, argument("--volume=/srv/factory/work/runs/42:/work/repo"));
    CHECK(test, argument("--volume=/srv/factory/work/cache/42:/cache"));
    CHECK(test, argument("--volume=/srv/factory/work/briefs/42:/work/brief:ro"));
    CHECK(test, argument("--volume=/data/toolchains:/work/repo/gate/toolchains/prefetched:ro"));
    CHECK(test, argument("--volume=/data/go/1/box/model.key:/run/factory/model.key:ro"));
    CHECK(test, argument("--volume=/data/go/1/box:/run/factory/out:ro"));
    CHECK(test, argument("--volume=/data/go/1/box/hosts:/etc/hosts:ro"));
}

static void t_the_agent_gets_ten_gibibytes_and_six_processors(ctest_t *test) {
    CHECK(test, refusal_of(local_image, "/data/secrets/model.key", "") == NULL);
    CHECK_EQ_U64(test, factory_agent_spec(&agent).mount_count, 6u);
    CHECK(test, argument("--memory=10737418240"));
    CHECK(test, argument("--memory-swap=10737418240"));
    CHECK(test, argument("--ulimit=core=0"));
    CHECK(test, argument("--cpus=6.000"));
    CHECK(test, argument("--pids-limit=2048"));
}

static void same_as(ctest_t *test, const char *const *kept, size_t count) {
    container_spec spec = factory_agent_spec(&agent);
    size_t offset = 0;
    size_t used;
    CHECK(test, container_run_list(&spec, &list));
    used = container_render(&list, (container_fill){.run_id = 42u}, text, sizeof text);
    for (size_t index = 0; index < count && offset < used; index++) {
        CHECK_EQ_STR(test, text + offset, kept[index]);
        offset += strlen(text + offset) + 1u;
    }
    CHECK_EQ_U64(test, offset, used);
    CHECK_EQ_U64(test, list.count, count);
}

static void t_the_first_place_is_the_argument_list_of_main(ctest_t *test) {
    CHECK(test, refusal_of(local_image, "/data/secrets/model.key", "/data/toolchains") == NULL);
    same_as(test, opencode_at_main, sizeof opencode_at_main / sizeof opencode_at_main[0]);
    CHECK(test, agy_refusal("/data/secrets/login", "gemini-helium-high") == NULL);
    same_as(test, agy_at_main, sizeof agy_at_main / sizeof agy_at_main[0]);
}

static void same_limits(ctest_t *test, const container_spec *first, const container_spec *beside) {
    CHECK_EQ_U64(test, beside->memory_bytes, first->memory_bytes);
    CHECK_EQ_U64(test, beside->cpu_millis, first->cpu_millis);
    CHECK_EQ_U64(test, beside->pids, first->pids);
    CHECK(test, first->offline && beside->offline);
    CHECK_EQ_STR(test, beside->image, first->image);
}

static void same_mounts(ctest_t *test, const container_spec *first, const container_spec *beside) {
    CHECK_EQ_U64(test, beside->mount_count, first->mount_count);
    for (uint32_t index = 0; index < first->mount_count; index++) {
        CHECK_EQ_STR(test, beside->mounts[index].target, first->mounts[index].target);
        CHECK(test, beside->mounts[index].read_only == first->mounts[index].read_only);
        if (index + 2u < first->mount_count) CHECK_EQ_STR(test, beside->mounts[index].source, first->mounts[index].source);
    }
    CHECK(test, first->mounts[first->mount_count - 2u].read_only && first->mounts[first->mount_count - 1u].read_only);
}

static void t_every_place_has_its_own_way_out(ctest_t *test) {
    static const char *const outs[CONTAINER_BESIDE] = {"/data/out/2/box", "/data/out/3/box", "/data/out/4/box"};
    static const char *const hosts[CONTAINER_BESIDE] = {"/data/out/2/box/hosts", "/data/out/3/box/hosts", "/data/out/4/box/hosts"};
    container_spec first;
    container_spec spec;
    CHECK(test, agy_refusal("/data/secrets/login", "gemini-helium-high") == NULL);
    first = factory_agent_spec(&agent);
    for (uint32_t index = 0; index < CONTAINER_BESIDE; index++) {
        spec = factory_agent_beside(&agent, index);
        same_limits(test, &first, &spec);
        same_mounts(test, &first, &spec);
        CHECK_EQ_U64(test, spec.place, CONTAINER_SECOND_PLACE + index);
        CHECK(test, container_run_list(&spec, &list));
        CHECK(test, container_render(&list, (container_fill){.run_id = 42u}, text, sizeof text) > 0u);
        CHECK_EQ_STR(test, spec.mounts[spec.mount_count - 2u].source, outs[index]);
        CHECK_EQ_STR(test, spec.mounts[spec.mount_count - 1u].source, hosts[index]);
    }
    CHECK_EQ_STR(test, first.mounts[first.mount_count - 2u].source, "/data/out/1/box");
    CHECK(test, refusal_of(local_image, "/data/secrets/model.key", "") == NULL);
    spec = factory_agent_beside(&agent, CONTAINER_BESIDE - 1u);
    CHECK(test, container_run_list(&spec, &list));
    CHECK_EQ_STR(test, spec.mounts[spec.mount_count - 3u].source, "/data/go/4/box/model.key");
    CHECK_EQ_STR(test, spec.mounts[spec.mount_count - 2u].source, "/data/go/4/box");
    CHECK_EQ_STR(test, spec.mounts[spec.mount_count - 1u].source, "/data/go/4/box/hosts");
}

static void t_bad_settings_are_refused_by_name(ctest_t *test) {
    memset(long_value, 'a', LONG_VALUE);
    CHECK(test, refused_for(refusal_of("factory-agent:3", "/data/secrets/model.key", ""), "FACTORY_AGENT_IMAGE must"));
    CHECK(test, refused_for(refusal_of(long_value, "/data/secrets/model.key", ""), "FACTORY_AGENT_IMAGE must"));
    CHECK(test, refused_for(refusal_of(local_image, "", ""), "needs FACTORY_MODEL_KEY_FILE"));
    CHECK(test, refused_for(refusal_of("", "/data/secrets/model.key", ""), "need FACTORY_AGENT_IMAGE"));
    CHECK(test, refused_for(refusal_of(local_image, "model.key", ""), "FACTORY_MODEL_KEY_FILE must"));
    CHECK(test, refused_for(refusal_of(local_image, "/home/agent/model.key", ""), "plain absolute paths"));
    CHECK(test, refused_for(refusal_of(local_image, "/data/secrets/model.key", "toolchains"), "plain absolute paths"));
    CHECK(test, refused_for(refusal_of(local_image, "/data/secrets/model.key", long_value), "plain absolute paths"));
}

static void t_the_scan_gets_the_program_and_the_key_file(ctest_t *test) {
    scan_rows_spec scan;
    CHECK(test, refusal_of(local_image, "/data/secrets/model.key", "") == NULL);
    scan = factory_agent_scan(&agent, "/srv/factory/blobs");
    CHECK_EQ_STR(test, scan.scan, "/srv/bin/factory-scan");
    CHECK_EQ_STR(test, scan.key_file, "/data/secrets/model.key");
    CHECK_EQ_STR(test, scan.blobs, "/srv/factory/blobs");
    CHECK(test, refusal_of("", "", "") == NULL);
    scan = factory_agent_scan(&agent, "/srv/factory/blobs");
    CHECK_EQ_STR(test, scan.key_file, "/dev/null");
}

static void t_the_reader_of_the_last_words_is_beside_the_scan(ctest_t *test) {
    said_rows_spec said;
    CHECK(test, refusal_of(local_image, "/data/secrets/model.key", "") == NULL);
    said = factory_agent_said(&agent, "/srv/factory/blobs");
    CHECK_EQ_STR(test, said.said, "/srv/bin/factory-said");
    CHECK_EQ_STR(test, said.key_file, "/data/secrets/model.key");
    CHECK_EQ_STR(test, said.blobs, "/srv/factory/blobs");
    CHECK(test, refusal_of("", "", "") == NULL);
    said = factory_agent_said(&agent, "/srv/factory/blobs");
    CHECK_EQ_STR(test, said.key_file, "/dev/null");
}

static void t_an_agent_without_a_scan_is_refused(ctest_t *test) {
    memset(long_value, 'a', LONG_VALUE);
    CHECK(test, refused_for(refusal_with(local_image, "/data/secrets/model.key", "", ""), "needs FACTORY_SCAN_FILE"));
    CHECK(test, refused_for(refusal_with(local_image, "/data/secrets/model.key", "", "factory-scan"), "needs FACTORY_SCAN_FILE"));
    CHECK(test, refused_for(refusal_with(local_image, "/data/secrets/model.key", "", long_value), "needs FACTORY_SCAN_FILE"));
    CHECK(test, refused_for(refusal_with("", "", "", "/srv/bin/factory-scan"), "need FACTORY_AGENT_IMAGE"));
}

static void t_agy_gets_its_login_in_place_of_the_key(ctest_t *test) {
    container_spec spec;
    CHECK(test, agy_refusal("/data/secrets/login", "") == NULL);
    spec = factory_agent_spec(&agent);
    CHECK_EQ_U64(test, spec.command_count, 3u);
    CHECK_EQ_STR(test, spec.command[0], "factory-agent");
    CHECK_EQ_STR(test, spec.command[1], "agy");
    CHECK_EQ_STR(test, spec.command[2], "gemini-helium-high");
    CHECK_EQ_U64(test, spec.mount_count, 6u);
    CHECK(test, argument("--network=none") && !argument("--network=bridge"));
    CHECK(test, argument("--volume=/data/out/1/box:/run/factory/out:ro"));
    CHECK(test, argument("--volume=/data/out/1/box/hosts:/etc/hosts:ro"));
    CHECK(test, argument("--volume=/data/secrets/login:/run/factory/agy-login:ro"));
    CHECK(test, !argument("--volume=/data/secrets/model.key:/run/factory/model.key:ro"));
    CHECK_EQ_STR(test, factory_agent_scan(&agent, "/blobs").key_file,
                 "/data/secrets/login/antigravity-cli/antigravity-oauth-token-unified");
    CHECK_EQ_STR(test, factory_agent_said(&agent, "/blobs").key_file, factory_agent_scan(&agent, "/blobs").key_file);
}

static void t_opencode_never_gets_the_login(ctest_t *test) {
    static const char *const engines[] = {"", "opencode"};
    for (size_t index = 0; index < sizeof engines / sizeof engines[0]; index++) {
        CHECK(test, engine_refusal(engines[index], "") == NULL);
        CHECK(test, argument("--volume=/data/go/1/box/model.key:/run/factory/model.key:ro"));
        CHECK(test, !argument("--volume=/data/secrets/login:/run/factory/agy-login:ro"));
        CHECK(test, argument("--network=none") && !argument("--volume=/data/out/1/box:/run/factory/out:ro"));
        CHECK(test, strstr(joined(), "/data/secrets") == NULL);
        CHECK_EQ_U64(test, factory_agent_spec(&agent).command_count, 2u);
    }
}

static void t_the_engine_and_the_login_are_checked_by_name(ctest_t *test) {
    CHECK(test, refused_for(engine_refusal("codex", ""), "FACTORY_ENGINE must be opencode or agy"));
    CHECK(test, refused_for(engine_refusal("AGY", ""), "FACTORY_ENGINE must be opencode or agy"));
    CHECK(test, refused_for(agy_refusal("", ""), "needs FACTORY_AGY_LOGIN_DIR"));
    CHECK(test, refused_for(agy_refusal("secrets/login", ""), "needs FACTORY_AGY_LOGIN_DIR"));
    CHECK(test, refused_for(agy_refusal("/data/../login", ""), "needs FACTORY_AGY_LOGIN_DIR"));
    CHECK(test, refused_for(agy_refusal("/home/someone/.gemini", ""), "plain absolute paths"));
}

static void t_a_login_path_ends_at_its_room(ctest_t *test) {
    size_t longest = CLONE_ROWS_PATH_MAX - strlen("/antigravity-cli/antigravity-oauth-token-unified");
    memset(long_value, 'a', LONG_VALUE);
    long_value[0] = '/';
    long_value[longest] = 0;
    CHECK(test, agy_refusal(long_value, "") == NULL);
    CHECK_EQ_U64(test, strlen(agent.key), CLONE_ROWS_PATH_MAX);
    long_value[longest] = 'a';
    long_value[longest + 1u] = 0;
    CHECK(test, refused_for(agy_refusal(long_value, ""), "needs FACTORY_AGY_LOGIN_DIR"));
    memset(long_value, 'a', LONG_VALUE);
}

static const char *out_refusal(const char *out) {
    factory_agent_settings given = {.image = core_str_from_cstr(local_image), .scan = core_str_from_cstr("/srv/bin/factory-scan"),
                                    .engine = core_str_from_cstr("agy"), .login = core_str_from_cstr("/data/secrets/login"),
                                    .out = core_str_from_cstr(out)};
    return factory_agent_refusal(&agent, &given, &places);
}

static void t_agy_needs_its_way_out(ctest_t *test) {
    size_t longest = CLONE_ROWS_PATH_MAX - strlen("/1/box/hosts");
    CHECK(test, out_refusal("/data/out") == NULL);
    CHECK(test, refused_for(out_refusal(""), "needs FACTORY_AGY_OUT_DIR"));
    CHECK(test, refused_for(out_refusal("out"), "needs FACTORY_AGY_OUT_DIR"));
    CHECK(test, refused_for(out_refusal("/data/../out"), "needs FACTORY_AGY_OUT_DIR"));
    CHECK(test, refused_for(out_refusal("/run/out"), "plain absolute paths"));
    memset(long_value, 'a', LONG_VALUE);
    long_value[0] = '/';
    long_value[longest] = 0;
    CHECK(test, out_refusal(long_value) == NULL);
    CHECK_EQ_U64(test, strlen(agent.hosts), CLONE_ROWS_PATH_MAX);
    long_value[longest] = 'a';
    long_value[longest + 1u] = 0;
    CHECK(test, refused_for(out_refusal(long_value), "needs FACTORY_AGY_OUT_DIR"));
    memset(long_value, 'a', LONG_VALUE);
}

static const char *opencode_out_refusal(const char *image, const char *out) {
    factory_agent_settings given = {.opencode_out = core_str_from_cstr(out), .image = core_str_from_cstr(image)};
    if (image[0] != 0) given.key = core_str_from_cstr("/data/secrets/model.key");
    if (image[0] != 0) given.scan = core_str_from_cstr("/srv/bin/factory-scan");
    return factory_agent_refusal(&agent, &given, &places);
}

static void t_opencode_needs_its_way_out(ctest_t *test) {
    size_t longest = CLONE_ROWS_PATH_MAX - strlen("/1/box/model.key");
    CHECK(test, opencode_out_refusal(local_image, "/data/go") == NULL);
    CHECK(test, refused_for(opencode_out_refusal("", "/data/go"), "need FACTORY_AGENT_IMAGE"));
    CHECK(test, refused_for(opencode_out_refusal(local_image, ""), "needs FACTORY_OPENCODE_OUT_DIR"));
    CHECK(test, refused_for(opencode_out_refusal(local_image, "go"), "needs FACTORY_OPENCODE_OUT_DIR"));
    CHECK(test, refused_for(opencode_out_refusal(local_image, "/data/../go"), "needs FACTORY_OPENCODE_OUT_DIR"));
    CHECK(test, refused_for(opencode_out_refusal(local_image, "/run/go"), "plain absolute paths"));
    memset(long_value, 'a', LONG_VALUE);
    long_value[0] = '/';
    long_value[longest] = 0;
    CHECK(test, opencode_out_refusal(local_image, long_value) == NULL);
    CHECK_EQ_U64(test, strlen(agent.stand_in), CLONE_ROWS_PATH_MAX);
    long_value[longest] = 'a';
    long_value[longest + 1u] = 0;
    CHECK(test, refused_for(opencode_out_refusal(local_image, long_value), "needs FACTORY_OPENCODE_OUT_DIR"));
    memset(long_value, 'a', LONG_VALUE);
}

static void t_a_model_belongs_to_its_engine(ctest_t *test) {
    static char name[FACTORY_AGENT_MODEL_BYTES];
    size_t longest = strlen("gemini-") + FACTORY_AGENT_NAME_MAX;
    CHECK(test, engine_refusal("opencode", "opencode-go/other-1.5") == NULL);
    CHECK_EQ_STR(test, factory_agent_spec(&agent).command[1], "opencode-go/other-1.5");
    CHECK(test, agy_refusal("/data/secrets/login", "gemini-helium-low") == NULL);
    CHECK_EQ_STR(test, factory_agent_spec(&agent).command[2], "gemini-helium-low");
    CHECK(test, refused_for(engine_refusal("opencode", "gemini-helium-low"), "FACTORY_MODEL must"));
    CHECK(test, refused_for(agy_refusal("/data/secrets/login", "opencode-go/other"), "FACTORY_MODEL must"));
    CHECK(test, refused_for(agy_refusal("/data/secrets/login", "gemini-"), "FACTORY_MODEL must"));
    CHECK(test, refused_for(agy_refusal("/data/secrets/login", "gemini-a b"), "FACTORY_MODEL must"));
    CHECK(test, refused_for(agy_refusal("/data/secrets/login", "gemini-a/../b"), "FACTORY_MODEL must"));
    memset(name, 'a', sizeof name - 1u);
    memcpy(name, "gemini-", strlen("gemini-"));
    name[longest] = 0;
    CHECK(test, agy_refusal("/data/secrets/login", name) == NULL);
    name[longest] = 'a';
    name[longest + 1u] = 0;
    CHECK(test, refused_for(agy_refusal("/data/secrets/login", name), "FACTORY_MODEL must"));
}

CTEST_SUITE("factory_agent",
            {"every_place_has_its_own_way_out", t_every_place_has_its_own_way_out},
            {"the_first_place_is_the_argument_list_of_main", t_the_first_place_is_the_argument_list_of_main},
            {"agy_gets_its_login_in_place_of_the_key", t_agy_gets_its_login_in_place_of_the_key},
            {"opencode_never_gets_the_login", t_opencode_never_gets_the_login},
            {"the_engine_and_the_login_are_checked_by_name", t_the_engine_and_the_login_are_checked_by_name},
            {"a_login_path_ends_at_its_room", t_a_login_path_ends_at_its_room},
            {"a_model_belongs_to_its_engine", t_a_model_belongs_to_its_engine},
            {"agy_needs_its_way_out", t_agy_needs_its_way_out},
            {"opencode_needs_its_way_out", t_opencode_needs_its_way_out},
            {"the_scan_gets_the_program_and_the_key_file", t_the_scan_gets_the_program_and_the_key_file},
            {"the_reader_of_the_last_words_is_beside_the_scan", t_the_reader_of_the_last_words_is_beside_the_scan},
            {"an_agent_without_a_scan_is_refused", t_an_agent_without_a_scan_is_refused},
            {"no_setting_runs_the_placeholder", t_no_setting_runs_the_placeholder},
            {"the_agent_gets_its_seven_mounts", t_the_agent_gets_its_seven_mounts},
            {"the_agent_gets_ten_gibibytes_and_six_processors", t_the_agent_gets_ten_gibibytes_and_six_processors},
            {"bad_settings_are_refused_by_name", t_bad_settings_are_refused_by_name})
