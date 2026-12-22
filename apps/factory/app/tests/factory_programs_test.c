#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/app/factory_programs.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/run_names/run_names.h"

static const char *const true_word[] = {"true"};
static factory_programs programs;

static container_spec small_spec(void) {
    container_spec spec = {.docker = "/usr/bin/docker", .prefix = "factory",
                           .image = "busybox@sha256:d08c8fa1bd2ff48a2e28bab531d5076edf66eed42730a526557206210ebe529c",
                           .command = true_word, .memory_bytes = 67108864u, .command_count = 1, .cpu_millis = 1000,
                           .pids = 64};
    return spec;
}

static void t_the_docker_row_comes_from_the_spec(ctest_t *test) {
    container_spec spec = small_spec();
    const procd_program *run = &programs.rows[FACTORY_PROGRAM_RUN];
    const procd_template *name = &programs.templates[FACTORY_PROGRAM_RUN][3];
    CHECK(test, factory_programs_build(&programs, &spec));
    CHECK_EQ_STR(test, run->name, "docker");
    CHECK_EQ_STR(test, run->path, "/usr/bin/docker");
    CHECK_EQ_U64(test, run->template_count, 16u);
    CHECK(test, run->templates == programs.templates[FACTORY_PROGRAM_RUN]);
    CHECK_EQ_STR(test, programs.templates[FACTORY_PROGRAM_RUN][0].prefix, "run");
    CHECK_EQ_U64(test, programs.templates[FACTORY_PROGRAM_RUN][0].slot, PROCD_SLOT_NONE);
    CHECK_EQ_STR(test, name->prefix, "--name=factory-");
    CHECK(test, name->suffix == NULL);
    CHECK_EQ_U64(test, name->slot, PROCD_SLOT_UINT);
    CHECK_EQ_U64(test, name->source, PROCD_FROM_RUN_ID);
    CHECK_EQ_STR(test, programs.templates[FACTORY_PROGRAM_RUN][15].prefix, "true");
    CHECK(test, !run->untrusted);
    CHECK_EQ_U64(test, run->env_count, 0u);
    CHECK_EQ_U64(test, run->nproc_limit, 0u);
}

static void t_the_kill_row_takes_the_run_id_from_the_request(ctest_t *test) {
    container_spec spec = small_spec();
    const procd_program *kill = &programs.rows[FACTORY_PROGRAM_KILL];
    const procd_template *target = &programs.templates[FACTORY_PROGRAM_KILL][2];
    CHECK(test, factory_programs_build(&programs, &spec));
    CHECK_EQ_STR(test, kill->name, "docker-kill");
    CHECK_EQ_STR(test, kill->path, "/usr/bin/docker");
    CHECK_EQ_U64(test, kill->template_count, 3u);
    CHECK_EQ_STR(test, programs.templates[FACTORY_PROGRAM_KILL][0].prefix, "kill");
    CHECK_EQ_STR(test, programs.templates[FACTORY_PROGRAM_KILL][1].prefix, "--signal=KILL");
    CHECK_EQ_STR(test, target->prefix, "factory-");
    CHECK_EQ_U64(test, target->slot, PROCD_SLOT_UINT);
    CHECK_EQ_U64(test, target->source, PROCD_FROM_REQUEST);
}

static void t_a_bad_spec_gives_no_rows(ctest_t *test) {
    container_spec spec = small_spec();
    spec.image = "busybox:latest";
    CHECK(test, !factory_programs_build(&programs, &spec));
    CHECK(test, !factory_programs_build(NULL, &spec));
    CHECK(test, !factory_programs_build(&programs, NULL));
}

static void t_the_driver_has_room_for_every_helper(ctest_t *test) {
    CHECK_EQ_U64(test, FACTORY_RUN_LIMIT, 8u);
    CHECK_EQ_U64(test, FACTORY_RUN_LIMIT, RUN_KEEP_ACTIVE_MAX + RUN_KEEP_HELPERS_MAX);
    CHECK(test, FACTORY_RUN_LIMIT >= 5);
    CHECK(test, FACTORY_RUN_LIMIT <= PROCD_RUNS_MAX);
}

static void t_the_rows_carry_the_names_the_runs_ask_for(ctest_t *test) {
    CHECK_EQ_STR(test, container_run_program, run_names_docker);
    CHECK_EQ_STR(test, container_kill_program, run_names_docker_kill);
}

CTEST_SUITE("factory_programs",
            {"the_rows_carry_the_names_the_runs_ask_for", t_the_rows_carry_the_names_the_runs_ask_for},
            {"the_docker_row_comes_from_the_spec", t_the_docker_row_comes_from_the_spec},
            {"the_kill_row_takes_the_run_id_from_the_request", t_the_kill_row_takes_the_run_id_from_the_request},
            {"a_bad_spec_gives_no_rows", t_a_bad_spec_gives_no_rows},
            {"the_driver_has_room_for_every_helper", t_the_driver_has_room_for_every_helper})
