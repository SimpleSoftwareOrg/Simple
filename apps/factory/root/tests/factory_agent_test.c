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
                                    .toolchains = core_str_from_cstr(toolchains), .scan = core_str_from_cstr(scan)};
    return factory_agent_refusal(&agent, &given, &places);
}

static const char *refusal_of(const char *image, const char *key, const char *toolchains) {
    return refusal_with(image, key, toolchains, image[0] == 0 ? "" : "/srv/bin/factory-scan");
}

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

static void t_no_setting_runs_the_placeholder(ctest_t *test) {
    container_spec spec;
    CHECK(test, refusal_of("", "", "") == NULL);
    spec = factory_agent_spec(&agent);
    CHECK_EQ_MEM(test, spec.image, 15u, "busybox@sha256:", 15u);
    CHECK_EQ_STR(test, spec.command[0], "awk");
    CHECK_EQ_U64(test, spec.mount_count, 3u);
    CHECK(test, container_spec_ok(&spec));
}

static void t_the_agent_gets_its_five_mounts(ctest_t *test) {
    container_spec spec;
    CHECK(test, refusal_of(local_image, "/data/secrets/model.key", "/data/toolchains") == NULL);
    spec = factory_agent_spec(&agent);
    CHECK_EQ_STR(test, spec.image, local_image);
    CHECK_EQ_STR(test, spec.command[0], "factory-agent");
    CHECK_EQ_STR(test, spec.command[1], "opencode-go/deepseek-v4.1-flash");
    CHECK_EQ_U64(test, spec.mount_count, 5u);
    CHECK(test, argument("--volume=/srv/factory/work/runs/42:/work/repo"));
    CHECK(test, argument("--volume=/srv/factory/work/cache/42:/cache"));
    CHECK(test, argument("--volume=/srv/factory/work/briefs/42:/work/brief:ro"));
    CHECK(test, argument("--volume=/data/toolchains:/work/repo/gate/toolchains/prefetched:ro"));
    CHECK(test, argument("--volume=/data/secrets/model.key:/run/factory/model.key:ro"));
}

static void t_the_agent_gets_eight_gibibytes_and_six_processors(ctest_t *test) {
    CHECK(test, refusal_of(local_image, "/data/secrets/model.key", "") == NULL);
    CHECK_EQ_U64(test, factory_agent_spec(&agent).mount_count, 4u);
    CHECK(test, argument("--memory=8589934592"));
    CHECK(test, argument("--cpus=6.000"));
    CHECK(test, argument("--pids-limit=2048"));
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

CTEST_SUITE("factory_agent",
            {"the_scan_gets_the_program_and_the_key_file", t_the_scan_gets_the_program_and_the_key_file},
            {"the_reader_of_the_last_words_is_beside_the_scan", t_the_reader_of_the_last_words_is_beside_the_scan},
            {"an_agent_without_a_scan_is_refused", t_an_agent_without_a_scan_is_refused},
            {"no_setting_runs_the_placeholder", t_no_setting_runs_the_placeholder},
            {"the_agent_gets_its_five_mounts", t_the_agent_gets_its_five_mounts},
            {"the_agent_gets_eight_gibibytes_and_six_processors", t_the_agent_gets_eight_gibibytes_and_six_processors},
            {"bad_settings_are_refused_by_name", t_bad_settings_are_refused_by_name})
