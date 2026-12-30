#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "tools/landaudit/landaudit.h"

enum { EXIT_CLEAN = 0, EXIT_FINDINGS = 1, EXIT_INPUT = 2, EXIT_OUTPUT = 3 };

typedef struct landaudit_cli {
    bool from_branch;
    bool has_now;
    uint64_t now_s;
    const char *git_program;
    const char *repo;
    const char *branch;
    const char *from_commit;
    const char *records_path;
    const char *old_times_path;
} landaudit_cli;

static landaudit_state main_state;
static landaudit_git main_git;
static char main_records_buf[LANDAUDIT_FILE_BYTES];
static char main_old_buf[LANDAUDIT_FILE_BYTES];

static bool write_stdout(void *context, const char *text, size_t length) {
    return fwrite(text, 1u, length, context) == length;
}

static bool load_file(const char *path, char *into, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    bool whole = false;
    if (file != NULL) {
        *text = (core_str_t){into, fread(into, 1u, LANDAUDIT_FILE_BYTES, file)};
        whole = ferror(file) == 0 && text->len < LANDAUDIT_FILE_BYTES;
        whole = fclose(file) == 0 && whole;
    }
    if (!whole) {
        (void)fprintf(stderr, "landaudit: %s: cannot be read or is too large\n", path);
    }
    return whole;
}

static bool add_positional(landaudit_cli *cli, const char *arg, uint32_t index) {
    if (index == 0u) {
        cli->repo = arg;
    } else if (index == 1u) {
        cli->branch = arg;
    } else if (index == 2u) {
        cli->from_commit = arg;
    } else if (index == 3u) {
        cli->records_path = arg;
    } else if (index == 4u) {
        cli->old_times_path = arg;
    } else {
        return false;
    }
    return true;
}

static bool handle_flag(int count, char **words, int *index, landaudit_cli *cli) {
    core_str_t word = core_str_from_cstr(words[*index]);
    if (core_str_eq(word, core_str_from_cstr("--from-branch"))) {
        cli->from_branch = true;
        return true;
    }
    if (core_str_eq(word, core_str_from_cstr("--git")) && *index + 1 < count) {
        *index += 1;
        cli->git_program = words[*index];
        return true;
    }
    if (core_str_eq(word, core_str_from_cstr("--now")) && *index + 1 < count) {
        *index += 1;
        cli->has_now = landaudit_parse_seconds(core_str_from_cstr(words[*index]), &cli->now_s);
        return cli->has_now;
    }
    return false;
}

static bool parse_args(int count, char **words, landaudit_cli *cli) {
    memset(cli, 0, sizeof *cli);
    cli->git_program = "/usr/bin/git";
    uint32_t pos = 0u;
    for (int index = 1; index < count; index++) {
        core_str_t word = core_str_from_cstr(words[index]);
        if (core_str_starts_with(word, core_str_from_cstr("--"))) {
            if (!handle_flag(count, words, &index, cli)) return false;
            continue;
        }
        if (!add_positional(cli, words[index], pos)) return false;
        pos += 1u;
    }
    return cli->from_branch ? (pos == 3u && !cli->has_now) : (pos == 4u || pos == 5u);
}

static bool load_optional_inputs(const landaudit_cli *cli) {
    core_str_t rec_text = {NULL, 0u};
    if (!load_file(cli->records_path, main_records_buf, &rec_text)) return false;
    landaudit_refusal rec_res = landaudit_parse_records(&main_state, rec_text);
    if (rec_res.fault != LANDAUDIT_FINE) {
        (void)fprintf(stderr, "landaudit: %s: line %u: %s\n", cli->records_path, rec_res.line,
                      landaudit_fault_text(rec_res.fault));
        return false;
    }
    if (cli->old_times_path == NULL) return true;
    core_str_t old_text = {NULL, 0u};
    if (!load_file(cli->old_times_path, main_old_buf, &old_text)) return false;
    landaudit_refusal old_res = landaudit_parse_old_times(&main_state, old_text);
    if (old_res.fault != LANDAUDIT_FINE) {
        (void)fprintf(stderr, "landaudit: %s: line %u: %s\n", cli->old_times_path, old_res.line,
                      landaudit_fault_text(old_res.fault));
        return false;
    }
    return true;
}

static int finish_output(const landaudit_cli *cli) {
    landaudit_out out = {stdout, write_stdout};
    bool ok_write = cli->from_branch ? landaudit_write_branch_list(&main_state, &out)
                                     : landaudit_write_report(&main_state, &out);
    if (!ok_write || fflush(stdout) != 0) {
        (void)fputs("landaudit: the output cannot be written\n", stderr);
        return EXIT_OUTPUT;
    }
    if (cli->from_branch) return EXIT_CLEAN;
    return main_state.finding_count == 0u ? EXIT_CLEAN : EXIT_FINDINGS;
}

static bool load_git_state(const landaudit_cli *cli) {
    landaudit_reset(&main_state);
    if (!landaudit_git_open(&main_git, cli->git_program, cli->repo)) {
        (void)fputs("landaudit: cannot open repository\n", stderr);
        return false;
    }
    if (!landaudit_git_load(&main_git, &main_state, core_str_from_cstr(cli->branch),
                            core_str_from_cstr(cli->from_commit))) {
        (void)fprintf(stderr, "landaudit: %s\n", main_git.why);
        return false;
    }
    return true;
}

static bool load_now(landaudit_cli *cli) {
    if (cli->from_branch || cli->has_now) return true;
    ports_wall_t wall = posix_wall_port(&main_git.clock);
    ports_wall_time_t present = {0};
    if (wall.ops->now_utc(wall.ctx, &present) != PORTS_WALL_OK || present.sec < 0) {
        (void)fputs("landaudit: the system clock cannot be read\n", stderr);
        return false;
    }
    cli->now_s = (uint64_t)present.sec;
    return true;
}

static bool drop_contained(const landaudit_cli *cli) {
    if (landaudit_git_drop_contained(&main_git, &main_state, core_str_from_cstr(cli->from_commit))) return true;
    (void)fprintf(stderr, "landaudit: %s\n", main_git.why);
    return false;
}

static bool prepare_state(const landaudit_cli *cli) {
    if (cli->from_branch) {
        return landaudit_group_commits(&main_state);
    }
    return landaudit_compare(&main_state, cli->now_s);
}

int main(int count, char **words) {
    landaudit_cli cli;
    if (!parse_args(count, words, &cli)) {
        (void)fputs("usage: landaudit [--git PROGRAM] [--now SECONDS] REPO BRANCH FROM_COMMIT RECORDS [OLD_TIMES]\n"
                    "       landaudit [--git PROGRAM] --from-branch REPO BRANCH FROM_COMMIT\n", stderr);
        return EXIT_INPUT;
    }
    if (!load_git_state(&cli) || !load_now(&cli)) return EXIT_INPUT;
    if (!cli.from_branch && (!load_optional_inputs(&cli) || !drop_contained(&cli))) return EXIT_INPUT;
    if (!prepare_state(&cli)) {
        (void)fputs("landaudit: findings or days limit exceeded\n", stderr);
        return EXIT_INPUT;
    }
    return finish_output(&cli);
}
