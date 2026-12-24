#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "tools/lake/placereplay/placereplay_play.h"

enum { EXIT_USAGE = 1, EXIT_INPUT = 2, EXIT_OUTPUT = 6, SMALL_BYTES = 65536, JOB_BYTES = 16777216 };

static char main_machine_text[SMALL_BYTES];
static char main_class_text[SMALL_BYTES];
static char main_job_text[JOB_BYTES];
static placereplay_machines main_machines;
static placereplay_classes main_classes;
static placereplay_jobs main_jobs;
static placereplay main_work;

static bool write_file(void *context, const char *text, size_t length) {
    return fwrite(text, 1, length, context) == length;
}

static bool load(const char *path, char *into, size_t capacity, core_str_t *text) {
    FILE *file = fopen(path, "rb");
    bool whole;
    if (file == NULL) return false;
    *text = (core_str_t){into, fread(into, 1, capacity, file)};
    whole = ferror(file) == 0 && text->len < capacity;
    return fclose(file) == 0 && whole;
}

static bool accepted(const char *path, uint32_t line) {
    if (line != 0) (void)fprintf(stderr, "placereplay: %s: line %u is refused\n", path, line);
    return line == 0;
}

static bool read_all(const placereplay_request *request) {
    placereplay_places places = {&main_machines, &main_classes};
    core_str_t machines;
    core_str_t classes;
    core_str_t jobs;
    if (!load(request->machines, main_machine_text, sizeof main_machine_text, &machines) ||
        !load(request->classes, main_class_text, sizeof main_class_text, &classes) ||
        !load(request->jobs, main_job_text, sizeof main_job_text, &jobs)) {
        (void)fputs("placereplay: an input file cannot be read or is too large\n", stderr);
        return false;
    }
    return accepted(request->machines, placereplay_read_machines(machines, &main_machines)) &&
           accepted(request->classes, placereplay_read_classes(classes, &main_classes)) &&
           accepted(request->jobs, placereplay_read_jobs(jobs, &places, &main_jobs));
}

static placereplay_rc play(const placereplay_request *request) {
    placereplay_input input = {&main_machines, &main_classes, &main_jobs, request->copies, request->seeds};
    placereplay_out table = {stdout, write_file};
    placereplay_out decisions = {NULL, write_file};
    placereplay_rc result;
    if (request->decisions == NULL) return placereplay_play(&main_work, &input, &table, NULL);
    decisions.context = fopen(request->decisions, "wb");
    if (decisions.context == NULL) return PLACEREPLAY_E_WRITE;
    result = placereplay_play(&main_work, &input, &table, &decisions);
    return fclose(decisions.context) == 0 ? result : PLACEREPLAY_E_WRITE;
}

int main(int count, char **arguments) {
    placereplay_request request;
    placereplay_rc result;
    if (!placereplay_request_of(count, arguments, &request)) {
        (void)fputs("usage: placereplay MACHINES CLASSES JOBS COPIES SEEDS [DECISIONS]\n"
                    "COPIES and SEEDS are 1 to 1000, and both 1 with DECISIONS\n",
                    stderr);
        return EXIT_USAGE;
    }
    if (!read_all(&request)) return EXIT_INPUT;
    result = play(&request);
    if (result == PLACEREPLAY_E_LIMIT) (void)fputs("placereplay: too many jobs with all copies, or machines or work outside the limits of placesim\n", stderr);
    if (result == PLACEREPLAY_E_LIMIT) return EXIT_INPUT;
    if (result == PLACEREPLAY_OK && fflush(stdout) == 0) return 0;
    (void)fputs("placereplay: the output cannot be written\n", stderr);
    return EXIT_OUTPUT;
}
