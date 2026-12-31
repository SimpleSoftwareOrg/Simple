#include <stdbool.h>
#include <string.h>

#include "apps/factory/projects/projects.h"
#include "apps/factory/root/factory_projects.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"

enum { FILE_MODE = 0600, SETTINGS_BYTES = 1024 };

static const char FIRST[] =
    "project=1\nname=Clock\nrepository=someone/clock\nbranch=main\nlabel=factory\nchecks=brief.md\nstarts=nobody\n"
    "release=none\nimage=clock@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char TWO[] =
    "project=1\nname=Clock\nrepository=someone/clock\nbranch=main\nlabel=factory\nchecks=brief.md\nstarts=nobody\n"
    "release=none\nimage=clock@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n"
    "project=2\nname=Kettle\nrepository=someone/kettle\nbranch=main\nlabel=ready\nchecks=brief.md\nstarts=nobody\n"
    "release=none\nimage=kettle@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char HALF[] = "project=2\nname=Kettle\n";

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char text[PROJECTS_FILE_MOST + 1];
static char settings[SETTINGS_BYTES];

static bool made_with(const char *setting) {
    hostsim_config given = {.root = &factory_root_config};
    core_buf_t line;
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    if (setting == NULL) return true;
    (void)core_buf_init(&line, settings, sizeof settings);
    core_buf_put_str(&line, core_str_from_cstr(sim_host.credentials));
    core_buf_put_str(&line, core_str_from_cstr(setting));
    given.credentials = settings;
    return !core_buf_overflow(&line) && hostsim_init(&sim_host, &given);
}

static bool starts(const char *setting, const char *bytes, size_t len) {
    ports_kfs_t files;
    if (!made_with(setting)) return false;
    files = hostsim_files(&sim_host, ROOT_PLACE_DATA);
    if (bytes != NULL && files.ops->replace(files.ctx, core_str_from_cstr(projects_file), (ports_bytes_t){bytes, len}, FILE_MODE) != PORTS_KFS_OK) {
        return false;
    }
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock) || hostsim_serve_keys(&sim_host) != 1) return false;
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static void t_the_factory_starts_with_a_good_file_and_without_one(ctest_t *test) {
    CHECK(test, starts(NULL, NULL, 0));
    CHECK(test, starts(NULL, FIRST, sizeof FIRST - 1u));
    CHECK(test, starts(NULL, TWO, sizeof TWO - 1u));
    CHECK(test, starts("FACTORY_ISSUE_LABEL=factory\n", TWO, sizeof TWO - 1u));
    memset(text, '#', sizeof text);
    memcpy(text, FIRST, sizeof FIRST - 1u);
    CHECK(test, starts(NULL, text, PROJECTS_FILE_MOST));
}

static const projects_row *lone_project(const factory_projects_given *given) {
    static factory_projects projects;
    if (!made_with(NULL)) return NULL;
    if (factory_projects_refusal(&projects, hostsim_files(&sim_host, ROOT_PLACE_DATA), given) != NULL) return NULL;
    return factory_projects_first(&projects);
}

static void t_without_a_file_the_settings_say_what_the_project_is(ctest_t *test) {
    static const char box[] = "clock@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    factory_projects_given given = {.image = core_str_from_cstr(box), .toolchains = core_str_from_cstr("/srv/tools"),
                                    .label = core_str_from_cstr("ticking")};
    const projects_row *row = lone_project(&given);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_STR(test, row->image, box);
    CHECK_EQ_STR(test, row->tools, "/srv/tools");
    CHECK_EQ_STR(test, row->label, "ticking");
}

static void t_a_wrong_file_stops_the_start_with_one_sentence(ctest_t *test) {
    CHECK(test, !starts(NULL, HALF, sizeof HALF - 1u));
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "factory: projects.conf: project 2 has no line repository"), 1);
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "projects.conf"), 1);
    CHECK(test, !starts(NULL, "", 0));
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "factory: projects.conf: project 1 is not there"), 1);
    memset(text, '#', sizeof text);
    CHECK(test, !starts(NULL, text, PROJECTS_FILE_MOST + 1));
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "factory: projects.conf must have at most 8,192 bytes"), 1);
}

static void t_the_image_of_the_settings_counts_for_project_1_alone(ctest_t *test) {
    static const char box[] = "newer@sha256:1123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    static factory_projects projects;
    factory_projects_given given = {.image = core_str_from_cstr(box)};
    CHECK(test, starts(NULL, TWO, sizeof TWO - 1u));
    CHECK(test, factory_projects_refusal(&projects, hostsim_files(&sim_host, ROOT_PLACE_DATA), &given) == NULL);
    CHECK_EQ_STR(test, factory_projects_first(&projects)->image, box);
    CHECK_EQ_STR(test, projects_find(&projects.list, 2)->image,
                 "kettle@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    given.image = core_str_from_cstr("");
    CHECK(test, factory_projects_refusal(&projects, hostsim_files(&sim_host, ROOT_PLACE_DATA), &given) == NULL);
    CHECK_EQ_STR(test, factory_projects_first(&projects)->image,
                 "clock@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
}

static void t_a_setting_that_says_something_else_is_refused_by_name(ctest_t *test) {
    CHECK(test, !starts("FACTORY_TOOLCHAINS=/srv/tools\n", TWO, sizeof TWO - 1u));
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "FACTORY_TOOLCHAINS is not the folder of tools of project 1"), 1);
    CHECK(test, !starts("FACTORY_ISSUE_LABEL=ready\n", TWO, sizeof TWO - 1u));
    CHECK_EQ_U64(test, hostsim_said(&sim_host, "FACTORY_ISSUE_LABEL is not the label of project 1"), 1);
}

CTEST_SUITE("factory_projects",
            {"the_factory_starts_with_a_good_file_and_without_one", t_the_factory_starts_with_a_good_file_and_without_one},
            {"without_a_file_the_settings_say_what_the_project_is", t_without_a_file_the_settings_say_what_the_project_is},
            {"a_wrong_file_stops_the_start_with_one_sentence", t_a_wrong_file_stops_the_start_with_one_sentence},
            {"the_image_of_the_settings_counts_for_project_1_alone", t_the_image_of_the_settings_counts_for_project_1_alone},
            {"a_setting_that_says_something_else_is_refused_by_name", t_a_setting_that_says_something_else_is_refused_by_name})
