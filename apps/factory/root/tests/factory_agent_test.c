#include <stddef.h>
#include <string.h>

#include "apps/factory/root/factory_agent.h"
#include "ctest/ctest.h"

static const char local_image[] = "factory-agent@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static factory_agent agent;
static char long_image[CONTAINER_IMAGE_MAX + 2];

static void t_no_setting_runs_the_placeholder(ctest_t *test) {
    container_spec spec;
    CHECK(test, factory_agent_image(&agent, (core_str_t){NULL, 0}));
    spec = factory_agent_spec(&agent);
    CHECK(test, strncmp(spec.image, "busybox@sha256:", 15u) == 0);
    CHECK_EQ_STR(test, spec.command[0], "awk");
    CHECK(test, container_spec_ok(&spec));
}

static void t_the_setting_names_the_image_by_digest(ctest_t *test) {
    CHECK(test, factory_agent_image(&agent, core_str_from_cstr(local_image)));
    CHECK_EQ_STR(test, factory_agent_spec(&agent).image, local_image);
    CHECK(test, !factory_agent_image(&agent, core_str_from_cstr("factory-agent:3")));
    memset(long_image, 'a', sizeof long_image - 1u);
    CHECK(test, !factory_agent_image(&agent, core_str_from_cstr(long_image)));
}

CTEST_SUITE("factory_agent",
            {"no_setting_runs_the_placeholder", t_no_setting_runs_the_placeholder},
            {"the_setting_names_the_image_by_digest", t_the_setting_names_the_image_by_digest})
