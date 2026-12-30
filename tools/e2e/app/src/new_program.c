#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/e2e/app/e2e_app.h"
#include "tools/e2e/app/e2e_program.h"
#include "tools/e2e/app/src/new_files.h"
#include "tools/e2e/app/src/new_lines.h"

enum {
    SIM_STORE = E2E_KIT_DATA + 1048576,
    DIRECTORY_MODE = 0700,
    GIVEN_BYTES = 32768
};

static e2e_runner runner;
static case_file file;
static char case_room[CASE_BYTES + 1];
static char transcript_room[E2E_TRANSCRIPT_BYTES];
static _Alignas(16) unsigned char sim_store[SIM_STORE];
static simfs_t sim;
static posix_fs_t directory;
static char case_directory[E2E_PATH_BYTES];
static e2e_outside_setup outside;
static bool outside_on;
static char outside_venue[E2E_OUTSIDE_VENUE_BYTES + 1];
static _Alignas(16) unsigned char outside_blobs[E2E_BLOB_STORE_BYTES];
static char exchanges_room[E2E_TRANSCRIPT_BYTES];
static core_buf_t exchanges;
static char given_room[GIVEN_BYTES];
static core_str_t given;
static char all_services[] = "7";
static char no_venue[] = "-";

static const char usage_text[] =
    "usage: e2e_app run <case file> <directory> <transcript file>\n"
    "       e2e_app sim <case file> <start event file or -> <transcript file> <event file>\n"
    "       e2e_app outside <services 1-7> <venue file or -> <case file> <start event file or -> <transcript file> <event file>\n"
    "                          <exchanges file>\n"
    "       e2e_app recorded <credentials file> <case file> <start event file> <transcript file> <event file>\n"
    "                           <exchanges file>\n"
    "       e2e_app lines <transcript file> <golden file>\n";

static e2e_exit say(core_buf_t *report, const char *lead, const char *detail, e2e_exit code) {
    core_buf_put_str(report, core_str_from_cstr(lead));
    core_buf_put_str(report, core_str_from_cstr(detail));
    core_buf_put_char(report, '\n');
    return code;
}

static bool read_case(const char *path, core_buf_t *report) {
    size_t length = 0;
    if (!new_files_read(path, case_room, sizeof case_room, &length)) {
        say(report, "cannot read ", path, E2E_EXIT_USAGE);
        return false;
    }
    if (case_read(&file, (core_str_t){case_room, length}, report) != CASE_OK) {
        core_buf_put_char(report, '\n');
        return false;
    }
    return new_files_directory_of(path, case_directory, sizeof case_directory);
}

static e2e_rc run_case(ports_kfs_t files, core_buf_t *transcript) {
    e2e_prepare(&runner, files, (e2e_bodies){case_directory, new_files_body});
    if (outside_on && (!e2e_outside(&runner, &outside, &exchanges) ||
                       !e2e_outside_blobs(&runner, outside_blobs, sizeof outside_blobs))) {
        return E2E_E_ARG;
    }
    runner.given_credentials = given;
    if (!core_buf_init(transcript, transcript_room, sizeof transcript_room)) {
        return E2E_E_ARG;
    }
    return e2e_run(&runner, &file, transcript);
}

static e2e_exit finish(e2e_rc result, core_buf_t *transcript, const char *path, core_buf_t *report) {
    if (!new_files_write(path, core_buf_str(transcript))) {
        return say(report, "cannot write ", path, E2E_EXIT_USAGE);
    }
    if (result != E2E_OK) {
        return say(report, "the case stopped: ", e2e_rc_text(result), E2E_EXIT_FAIL);
    }
    return E2E_EXIT_OK;
}

static e2e_exit run_real(char **arguments, core_buf_t *report, const posix_fs_sys_t *system) {
    core_buf_t transcript;
    e2e_rc result;
    ports_kfs_t files;
    if (!read_case(arguments[2], report)) {
        return E2E_EXIT_USAGE;
    }
    if (posix_fs_open(&directory, system, NULL, (posix_fs_dir_t){arguments[3], DIRECTORY_MODE}) != PORTS_KFS_OK) {
        return say(report, "cannot open the directory ", arguments[3], E2E_EXIT_USAGE);
    }
    files = posix_fs_port(&directory);
    result = run_case(files, &transcript);
    posix_fs_close(&directory);
    return finish(result, &transcript, arguments[4], report);
}

static bool open_simulated(const char *start) {
    size_t disk = e2e_disk_bytes();
    size_t need = disk == 0 ? 0 : simfs_storage_bytes(E2E_SIM_FILES, disk);
    if (need == 0 || need > sizeof sim_store || !simfs_init(&sim, (simfs_storage){sim_store, need}, E2E_SIM_FILES, disk)) {
        return false;
    }
    return strcmp(start, "-") == 0 || new_files_load(simfs_port(&sim), e2e_file_name(), start);
}

static e2e_exit run_simulated(char **arguments, core_buf_t *report) {
    core_buf_t transcript;
    e2e_rc result;
    e2e_exit code;
    if (!read_case(arguments[2], report)) {
        return E2E_EXIT_USAGE;
    }
    if (!open_simulated(arguments[3])) {
        return say(report, "cannot load the start event file ", arguments[3], E2E_EXIT_USAGE);
    }
    result = run_case(simfs_port(&sim), &transcript);
    code = finish(result, &transcript, arguments[4], report);
    if (new_files_has(simfs_port(&sim), e2e_file_name()) &&
        !new_files_save(simfs_port(&sim), e2e_file_name(), arguments[5])) {
        return say(report, "cannot write ", arguments[5], E2E_EXIT_USAGE);
    }
    return code;
}

static bool outside_from(const char *services_text, const char *venue_path) {
    uint32_t services = 0;
    size_t length = 0;
    if (!e2e_outside_services_of(services_text, &services) || !core_buf_init(&exchanges, exchanges_room, sizeof exchanges_room)) {
        return false;
    }
    if (strcmp(venue_path, "-") != 0 && !new_files_read(venue_path, outside_venue, sizeof outside_venue, &length)) {
        return false;
    }
    outside_on = true;
    return e2e_outside_setup_venue(&outside, services, (core_str_t){outside_venue, length});
}

static e2e_exit run_outside(char **arguments, core_buf_t *report) {
    e2e_exit code;
    if (!outside_from(arguments[2], arguments[3])) {
        return say(report, "cannot use the services or the venue file ", arguments[3], E2E_EXIT_USAGE);
    }
    code = run_simulated(arguments + 2, report);
    if (!new_files_write(arguments[8], core_buf_str(&exchanges))) {
        return say(report, "cannot write ", arguments[8], E2E_EXIT_USAGE);
    }
    return code;
}

static void report_lines(core_buf_t *report) {
    for (uint32_t index = 0; index < hostsim_line_count(&runner.sim); index++) {
        const hostsim_line *line = hostsim_line_at(&runner.sim, index);
        if (line == NULL || strstr(line->text, "https: ") == NULL) continue;
        say(report, "line: ", line->text, E2E_EXIT_OK);
    }
}

static e2e_exit recorded_verdict(e2e_exit code, core_buf_t *report) {
    bool refused = hostsim_said(&runner.sim, "answer refused") > 0;
    refused = refused || hostsim_said(&runner.sim, "could not be filled") > 0;
    report_lines(report);
    core_buf_put_str(report, core_str_from_cstr("recorded: answers left "));
    core_buf_put_u64(report, runner.outside_queue.count);
    core_buf_put_str(report, core_str_from_cstr(", requests unanswered "));
    core_buf_put_u64(report, runner.counts.unanswered);
    core_buf_put_str(report, core_str_from_cstr(refused ? ", an answer was refused\n" : ", no answer refused\n"));
    if (code != E2E_EXIT_OK) return code;
    return refused || runner.outside_queue.count > 0 ? E2E_EXIT_FAIL : E2E_EXIT_OK;
}

static void put_route_symbol(core_buf_t *routes, char symbol, uint32_t *spaces) {
    if (symbol == '\n') {
        if (*spaces < 4) core_buf_put_char(routes, symbol);
        *spaces = 0;
        return;
    }
    if (symbol == ' ') (*spaces)++;
    if (*spaces == 4 && symbol == ' ') core_buf_put_char(routes, '\n');
    if (*spaces < 4) core_buf_put_char(routes, symbol);
}

static bool write_routes(const char *path) {
    core_str_t log = core_buf_str(&exchanges);
    core_buf_t routes;
    uint32_t spaces = 0;
    if (!core_buf_init(&routes, transcript_room, sizeof transcript_room)) return false;
    for (size_t index = 0; index < log.len; index++) put_route_symbol(&routes, log.ptr[index], &spaces);
    return !core_buf_overflow(&routes) && new_files_write(path, core_buf_str(&routes));
}

static e2e_exit recorded_case(char **arguments, core_buf_t *report) {
    core_buf_t transcript;
    e2e_exit code;
    if (!read_case(arguments[3], report)) return E2E_EXIT_USAGE;
    if (!open_simulated(arguments[4])) {
        return say(report, "cannot load the start event file ", arguments[4], E2E_EXIT_USAGE);
    }
    code = finish(run_case(simfs_port(&sim), &transcript), &transcript, arguments[5], report);
    if (new_files_has(simfs_port(&sim), e2e_file_name()) &&
        !new_files_save(simfs_port(&sim), e2e_file_name(), arguments[6])) {
        return say(report, "cannot write ", arguments[6], E2E_EXIT_USAGE);
    }
    return code;
}

static e2e_exit run_recorded(char **arguments, core_buf_t *report) {
    size_t length = 0;
    e2e_exit code;
    if (!new_files_read(arguments[2], given_room, sizeof given_room, &length) || length == 0) {
        return say(report, "cannot read the credentials file ", arguments[2], E2E_EXIT_USAGE);
    }
    given = (core_str_t){given_room, length};
    if (!outside_from(all_services, no_venue)) {
        return say(report, "cannot set up the services", "", E2E_EXIT_USAGE);
    }
    code = recorded_verdict(recorded_case(arguments, report), report);
    if (!write_routes(arguments[7])) {
        return say(report, "cannot write ", arguments[7], E2E_EXIT_USAGE);
    }
    return code;
}

static e2e_exit golden_lines_run(char **arguments, core_buf_t *report) {
    core_buf_t lines;
    size_t length = 0;
    if (!new_files_read(arguments[2], transcript_room, sizeof transcript_room, &length)) {
        return say(report, "cannot read ", arguments[2], E2E_EXIT_USAGE);
    }
    if (!core_buf_init(&lines, exchanges_room, sizeof exchanges_room) ||
        !new_lines_split((core_str_t){transcript_room, length}, &lines)) {
        return say(report, "cannot split ", arguments[2], E2E_EXIT_FAIL);
    }
    if (!new_files_write(arguments[3], core_buf_str(&lines))) {
        return say(report, "cannot write ", arguments[3], E2E_EXIT_USAGE);
    }
    return E2E_EXIT_OK;
}

static bool command_is(int count, char **arguments, const char *name, int wanted) {
    return count == wanted && strcmp(arguments[1], name) == 0;
}

static e2e_exit run_named(int count, char **arguments, core_buf_t *report) {
    if (command_is(count, arguments, "sim", 6)) {
        return run_simulated(arguments, report);
    }
    if (command_is(count, arguments, "outside", 9)) {
        return run_outside(arguments, report);
    }
    if (command_is(count, arguments, "recorded", 8)) {
        return run_recorded(arguments, report);
    }
    if (command_is(count, arguments, "lines", 4)) {
        return golden_lines_run(arguments, report);
    }
    return say(report, usage_text, "", E2E_EXIT_USAGE);
}

e2e_exit e2e_program(int count, char **arguments, core_buf_t *report) {
    return e2e_program_on(count, arguments, report, &posix_fs_sys_libc);
}

e2e_exit e2e_program_on(int count, char **arguments, core_buf_t *report, const posix_fs_sys_t *system) {
    if (arguments == NULL || count < 2 || system == NULL) {
        return say(report, usage_text, "", E2E_EXIT_USAGE);
    }
    if (command_is(count, arguments, "run", 5)) {
        return run_real(arguments, report, system);
    }
    return run_named(count, arguments, report);
}
