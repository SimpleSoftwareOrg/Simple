#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/projects/projects.h"
#include "apps/factory/root/factory_procs.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/again_files.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"

enum { WIRED_FILE_MODE = 0600, WIRED_FILE_BYTES = 2048 };

typedef struct wired_word {
    const char *row;
    const char *text;
} wired_word;

static const char wired_first[] =
    "project=1\nname=Clock\nrepository=someone/clock\nbranch=main\nlabel=ticking\nchecks=brief.md\nstarts=nobody\n"
    "release=none\nimage=agent@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char wired_second[] =
    "project=2\nname=Kettle\nrepository=someone/kettle\nbranch=main\nlabel=boiling\nchecks=brief.md\nstarts=nobody\n"
    "release=none\nimage=kettle@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\n";
static const char wired_gate[] = "gate_repository=someone/gate\ngate_branch=main\n";

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char conf[WIRED_FILE_BYTES];
static char tools[AGAIN_PATH_BYTES];
static core_buf_t conf_text;

static void tell(const char *text) {
    core_buf_put_str(&conf_text, core_str_from_cstr(text));
}

static void tell_tools(const char *folder) {
    tell(wired_gate);
    tell("tools=");
    tell(folder);
    tell("\n");
}

static bool begin(void) {
    const char *end;
    if (!again_files_make()) return false;
    end = strrchr(again_scan_file, '/');
    if (end == NULL) return false;
    memset(tools, 0, sizeof tools);
    for (size_t index = 0; again_scan_file + index != end; index++) tools[index] = again_scan_file[index];
    return core_buf_init(&conf_text, conf, sizeof conf);
}

static bool starts(void) {
    hostsim_config given = {.root = &factory_root_config};
    ports_kfs_t files;
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    given.credentials = again_files_settings(sim_host.credentials, AGAIN_OPENCODE);
    if (!hostsim_init(&sim_host, &given)) return false;
    files = hostsim_files(&sim_host, ROOT_PLACE_DATA);
    if (files.ops->replace(files.ctx, core_str_from_cstr(projects_file), (ports_bytes_t){conf, core_buf_len(&conf_text)}, WIRED_FILE_MODE) !=
        PORTS_KFS_OK) {
        return false;
    }
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock) || hostsim_serve_keys(&sim_host) != 1) return false;
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool piece_says(const char *piece, const char *text) {
    return piece != NULL && strstr(piece, text) != NULL;
}

static bool row_says(const char *name, const char *text) {
    const factory_programs *made = factory_procs_view().programs;
    for (uint32_t index = 0; index < made->row_count; index++) {
        const procd_program *row = &made->rows[index];
        if (strcmp(row->name, name) != 0) continue;
        for (uint32_t word = 0; word < row->template_count; word++) {
            if (piece_says(row->templates[word].prefix, text) || piece_says(row->templates[word].suffix, text)) return true;
        }
    }
    return false;
}

static void check_words(ctest_t *test, const wired_word *words, size_t count, bool said) {
    for (size_t index = 0; index < count; index++) CHECK(test, row_says(words[index].row, words[index].text) == said);
}

static void t_the_first_project_is_what_the_file_says(ctest_t *test) {
    static const wired_word own[] = {{"gh-issue", "name:\"clock\""}, {"gh-issues", "someone/clock"}, {"gh-issues", "ticking"},
                                     {"git-push", "someone/clock"},  {"gh-pull", "someone/clock"},   {"git-gate", "HEAD"}};
    static const wired_word foreign[] = {{"git-gate", "gate-mirror"}, {"docker", "toolchains"}};
    CHECK(test, begin());
    tell(wired_first);
    CHECK(test, starts());
    check_words(test, own, sizeof own / sizeof own[0], true);
    check_words(test, foreign, sizeof foreign / sizeof foreign[0], false);
    CHECK(test, !factory_procs_view().dirs->other_tools);
    again_files_remove();
}

static void t_the_tools_of_the_first_project_come_from_the_file(ctest_t *test) {
    CHECK(test, begin());
    tell(wired_first);
    tell_tools(tools);
    CHECK(test, starts());
    CHECK(test, row_says("docker", tools) && row_says("docker", "toolchains"));
    CHECK(test, row_says("git-gate", "gate-mirror"));
    again_files_remove();
}

static void t_a_second_project_gets_its_rows_and_its_tools(ctest_t *test) {
    static const wired_word own[] = {{"gh-issue-p2", "name:\"kettle\""}, {"gh-issues-p2", "boiling"},
                                     {"git-push-p2", "someone/kettle"},  {"git-clone-p2", "work/mirror-p2"},
                                     {"git-gate-p2", "work/gate-mirror-p2"}, {"docker-p2", "kettle@sha256:"}};
    CHECK(test, begin());
    tell(wired_first);
    tell(wired_second);
    tell_tools(tools);
    CHECK(test, starts());
    check_words(test, own, sizeof own / sizeof own[0], true);
    CHECK(test, row_says("docker-p2", tools) && row_says("docker-p2", "toolchains") && !row_says("docker", "toolchains"));
    CHECK(test, factory_procs_view().dirs->other_tools);
    again_files_remove();
}

static void check_bad_tools(ctest_t *test, const char *folder, const char *want) {
    CHECK(test, begin());
    tell(wired_first);
    tell(wired_second);
    tell_tools(folder);
    CHECK(test, !starts());
    CHECK_EQ_U64(test, hostsim_said(&sim_host, want), 1);
    again_files_remove();
}

static void t_bad_tools_of_a_second_project_stop_the_start(ctest_t *test) {
    check_bad_tools(test, "/home/tools", "factory: projects.conf: the tools of project 2 must be a plain absolute path outside");
    check_bad_tools(test, "/srv/no-such-folder/tools", "factory: projects.conf: the tools of project 2 must be an existing directory");
}

static void t_a_closed_project_needs_no_tools(ctest_t *test) {
    CHECK(test, begin());
    tell(wired_first);
    tell(wired_second);
    tell_tools("/srv/no-such-folder/tools");
    tell("state=closed\n");
    CHECK(test, starts());
    again_files_remove();
}

CTEST_SUITE("factory_wired", {"the_first_project_is_what_the_file_says", t_the_first_project_is_what_the_file_says},
            {"the_tools_of_the_first_project_come_from_the_file", t_the_tools_of_the_first_project_come_from_the_file},
            {"a_second_project_gets_its_rows_and_its_tools", t_a_second_project_gets_its_rows_and_its_tools},
            {"bad_tools_of_a_second_project_stop_the_start", t_bad_tools_of_a_second_project_stop_the_start},
            {"a_closed_project_needs_no_tools", t_a_closed_project_needs_no_tools})
