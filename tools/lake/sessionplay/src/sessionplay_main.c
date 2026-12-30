#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "lib/base/core/parse.h"
#include "tools/lake/sessionplay/sessionplay.h"

enum { EXIT_USAGE = 1, EXIT_INPUT = 2, EXIT_OUTPUT = 6, TEXT_BYTES = 65536, ARG_COUNT = 4 };

static char main_machine_text[TEXT_BYTES];
static char main_profile_text[TEXT_BYTES];
static sessionplay_machines main_machines;
static sessionplay_profiles main_profiles;
static sessionplay_work main_work;
static sessionplay_summary main_summary;

static bool write_stdout(void *context, const char *text, size_t length) {
    return fwrite(text, 1, length, context) == length;
}

static bool load_file(const char *path, char *into, size_t capacity, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    bool whole;
    if (file == NULL) return false;
    *text = (core_str_t){into, fread(into, 1, capacity, file)};
    whole = ferror(file) == 0 && text->len < capacity;
    return fclose(file) == 0 && whole;
}

static bool parse_seeds(const char *text, uint32_t *seeds) {
    uint64_t parsed = 0;
    if (!core_parse_u64(core_str_from_cstr(text), &parsed) || parsed == 0 || parsed > SESSIONPLAY_MAX_SEEDS) return false;
    *seeds = parsed & UINT32_MAX;
    return true;
}

static bool accepted(const char *path, uint32_t line) {
    if (line != 0) (void)fprintf(stderr, "sessionplay: %s: line %u is refused\n", path, line);
    return line == 0;
}

static bool load_inputs(const char *machines_path, const char *profiles_path) {
    core_str_t machines_text;
    core_str_t profiles_text;
    if (!load_file(machines_path, main_machine_text, sizeof main_machine_text, &machines_text) ||
        !load_file(profiles_path, main_profile_text, sizeof main_profile_text, &profiles_text)) {
        (void)fputs("sessionplay: an input file cannot be read or is too large\n", stderr);
        return false;
    }
    return accepted(machines_path, sessionplay_read_machines(machines_text, &main_machines)) &&
           accepted(profiles_path, sessionplay_read_profiles(profiles_text, &main_profiles));
}

static int run_and_report(uint32_t seeds) {
    sessionplay_input input = {&main_machines, &main_profiles, seeds};
    sessionplay_out out = {stdout, write_stdout};
    sessionplay_rc status = sessionplay_run(&main_work, &input, &main_summary);
    if (status == SESSIONPLAY_E_LIMIT) {
        (void)fputs("sessionplay: input is outside the limits of placesim\n", stderr);
        return EXIT_INPUT;
    }
    if (status == SESSIONPLAY_OK && sessionplay_write_summary(&main_summary, main_work.line, sizeof main_work.line, &out) &&
        fflush(stdout) == 0) {
        return 0;
    }
    (void)fputs("sessionplay: the output cannot be written\n", stderr);
    return EXIT_OUTPUT;
}

int main(int count, char **arguments) {
    uint32_t seeds = 0;
    if (count != ARG_COUNT || !parse_seeds(arguments[3], &seeds)) {
        (void)fputs("usage: sessionplay MACHINES SESSIONS SEEDS\nSEEDS is 1 to 1000\n", stderr);
        return EXIT_USAGE;
    }
    if (!load_inputs(arguments[1], arguments[2])) return EXIT_INPUT;
    return run_and_report(seeds);
}
